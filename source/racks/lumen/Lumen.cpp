#include "Lumen.h"

namespace rs
{
namespace
{
inline double lufs (double meanSquareSum) noexcept { return meanSquareSum > 1.0e-15 ? -0.691 + 10.0 * std::log10 (meanSquareSum) : -120.0; }
inline int binOf (double l) noexcept { return juce::jlimit (0, 750, (int) std::floor ((l + 70.0) * 10.0)); }
}

void LumenProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    // ponderacion K (coeficientes analogicos de BS.1770 transformados a la tasa actual)
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan (dsp::pi * f0 / fs), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        for (auto& b : shelf) b.set (Vh + Vb * K / Q + K * K, 2.0 * (K * K - Vh), Vh - Vb * K / Q + K * K, a0, 2.0 * (K * K - 1.0), 1.0 - K / Q + K * K);
    }
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan (dsp::pi * f0 / fs);
        const double a0 = 1.0 + K / Q + K * K;
        for (auto& b : hp) b.set (a0, -2.0 * a0, a0, a0, 2.0 * (K * K - 1.0), 1.0 - K / Q + K * K);  // b = 1,-2,1
    }
    subLen = juce::jmax (1, (int) std::lround (fs * 0.1));
    inMeter.prepare (fs);
    reset();
}

void LumenProcessor::reset()
{
    for (int c = 0; c < 2; ++c) { shelf[c].reset(); hp[c].reset(); tp[c].reset(); }
    subCount = 0; subEnergy = 0;
    std::fill (std::begin (ring), std::end (ring), 0.0); ringPos = ringFill = 0;
    sxy = sxx = syy = 0;
    clearIntegration();
}

void LumenProcessor::clearIntegration() noexcept
{
    iEnergy.fill (0); sEnergy.fill (0); iCount.fill (0); sCount.fill (0);
    iLufs = -120.0f; lra = 0.0f; tpMax = -120.0f; peakHold = 0;
}

void LumenProcessor::computeIntegrated()
{
    // integrada: compuerta absoluta -70 LUFS, luego relativa -10 LU
    double e = 0; long cnt = 0;
    for (int b = 0; b < bins; ++b) { e += iEnergy[(size_t) b]; cnt += iCount[(size_t) b]; }
    if (cnt > 0)
    {
        const double rel = lufs (e / cnt) - 10.0;
        double e2 = 0; long c2 = 0;
        for (int b = binOf (rel); b < bins; ++b) { e2 += iEnergy[(size_t) b]; c2 += iCount[(size_t) b]; }
        iLufs = c2 > 0 ? (float) lufs (e2 / c2) : -120.0f;
    }
    // LRA (EBU Tech 3342): compuerta relativa -20 LU sobre corto plazo, percentiles 10 y 95
    double se = 0; long sc = 0;
    for (int b = 0; b < bins; ++b) { se += sEnergy[(size_t) b]; sc += sCount[(size_t) b]; }
    if (sc > 0)
    {
        const int start = binOf (lufs (se / sc) - 20.0);
        long total = 0;
        for (int b = start; b < bins; ++b) total += sCount[(size_t) b];
        if (total > 0)
        {
            const long p10 = (long) std::ceil (total * 0.10), p95 = (long) std::ceil (total * 0.95);
            long acc = 0; int lo = start, hi = start;
            for (int b = start; b < bins; ++b)
            {
                const long before = acc;
                acc += sCount[(size_t) b];
                if (before < p10 && acc >= p10) lo = b;
                if (before < p95 && acc >= p95) { hi = b; break; }
            }
            lra = (float) ((hi - lo) * 0.1);
        }
    }
}

void LumenProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    const auto* L = io.getReadPointer (0);
    const auto* R = io.getReadPointer (1);
    const bool running = params.on (run), useTp = params.on (truePk);
    const bool rst = params.on (reset_);
    if (rst && ! lastReset) clearIntegration();   // RESET momentaneo: flanco de subida
    lastReset = rst;
    const float corrC = dsp::coefForMs (300.0, fs);

    float pk = 0;
    for (int i = 0; i < n; ++i)
    {
        const float l = dsp::sanitize (L[i]), r = dsp::sanitize (R[i]);
        const float kl = hp[0].process (shelf[0].process (l));
        const float kr = hp[1].process (shelf[1].process (r));
        subEnergy += (double) kl * kl + (double) kr * kr;
        pk = juce::jmax (pk, useTp ? juce::jmax (tp[0].process (l), tp[1].process (r)) : juce::jmax (std::abs (l), std::abs (r)));
        sxy = l * r + corrC * (sxy - l * r);
        sxx = l * l + corrC * (sxx - l * l);
        syy = r * r + corrC * (syy - r * r);

        if (++subCount >= subLen)
        {
            ring[ringPos] = subEnergy / subLen;
            ringPos = (ringPos + 1) % 30; ringFill = juce::jmin (30, ringFill + 1);
            subEnergy = 0; subCount = 0;

            auto windowMean = [&] (int k)
            {
                double s = 0; const int m = juce::jmin (k, ringFill);
                for (int j = 1; j <= m; ++j) s += ring[(ringPos - j + 30) % 30];
                return m > 0 ? s / m : 0.0;
            };
            const double eM = windowMean (4), eS = windowMean (30);
            const double lm = lufs (eM), ls = lufs (eS);
            mLufs = (float) lm; sLufs = (float) ls;
            if (running)
            {
                if (ringFill >= 4 && lm > -70.0) { iEnergy[(size_t) binOf (lm)] += eM; ++iCount[(size_t) binOf (lm)]; }
                if (ringFill >= 30 && ls > -70.0) { sEnergy[(size_t) binOf (ls)] += eS; ++sCount[(size_t) binOf (ls)]; }
                computeIntegrated();
            }
        }
    }
    for (int c = 0; c < 2; ++c) { shelf[c].sanitizeState(); hp[c].sanitizeState(); }
    if (running && pk > peakHold) { peakHold = pk; tpMax = (float) dsp::LevelMeter::gainToDbF (pk); }
    const double den = std::sqrt (sxx * syy);
    corr = den > 1.0e-12 ? (float) juce::jlimit (-1.0, 1.0, sxy / den) : 0.0f;
}

void LumenProcessor::getMeters (MeterFrame& f)
{
    for (int c = 0; c < 2; ++c)
    {
        f.inPeak[c] = f.outPeak[c] = inMeter.takePeakDb (c);
        f.inRms[c] = f.outRms[c] = inMeter.rmsDb (c);
    }
    f.extra[0] = mLufs; f.extra[1] = sLufs; f.extra[2] = iLufs; f.extra[3] = lra; f.extra[4] = tpMax; f.extra[5] = corr;
    static const float targets[] = { -23.0f, -16.0f, -14.0f };
    f.extra[6] = targets[params.index (target)];
}
} // namespace rs
