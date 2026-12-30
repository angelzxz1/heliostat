#include "Meridian.h"

namespace rs
{
void MeridianProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    decim = juce::jmax (1, (int) std::round (fs / 12000.0));
    dsRate = fs / decim;
    for (auto& b : aa) b.lowpass (fs, dsRate * 0.42, 0.7071);
    fifoBuf.assign ((size_t) fifo.getTotalSize(), 0.0f);
    window.assign (2048, 0.0f);       // ~170 ms a 12 kHz: alcanza para 30 Hz
    scratch.assign (2048, 0.0f);
    windowFill = 0;
    outRamp.prepare (fs, 5.0);
    outRamp.reset (1.0f);
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void MeridianProcessor::reset()
{
    for (auto& b : aa) b.reset();
    fifo.reset();
    decimCount = 0; decimAcc = 0;
}

void MeridianProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    const auto* L = io.getReadPointer (0);
    const auto* R = io.getReadPointer (1);

    // diezmado a ~12 kHz hacia el FIFO de analisis (sin locks)
    int s1, n1, s2, n2;
    fifo.prepareToWrite (n / decim + 1, s1, n1, s2, n2);
    int written = 0;
    for (int i = 0; i < n; ++i)
    {
        const float x = aa[1].process (aa[0].process (0.5f * (L[i] + R[i])));
        if (++decimCount >= decim)
        {
            decimCount = 0;
            if (written < n1) fifoBuf[(size_t) (s1 + written)] = x;
            else if (written - n1 < n2) fifoBuf[(size_t) (s2 + written - n1)] = x;
            else continue;
            ++written;
        }
    }
    fifo.finishedWrite (written);
    for (auto& b : aa) b.sanitizeState();

    // MUTE silencia (salvo THRU)
    outRamp.set (params.on (mute) && ! params.on (thru) ? 0.0f : 1.0f);
    if (outRamp.smoothing() || outRamp.cur < 1.0f)
        for (int i = 0; i < n; ++i)
        {
            const float g = outRamp.next();
            io.getWritePointer (0)[i] *= g; io.getWritePointer (1)[i] *= g;
        }
    outMeter.process (io, n);
}

float MeridianProcessor::detectPitch (const float* x, int W, double rate, float minHz, float maxHz, std::vector<float>& d)
{
    // YIN: diferencia acumulada normalizada + interpolacion parabolica
    const int tauMax = juce::jmin (W / 2, (int) (rate / minHz) + 2);
    const int tauMin = juce::jmax (2, (int) (rate / maxHz));
    const int len = W - tauMax;
    if (len < 16) return 0;
    if ((int) d.size() < tauMax + 2) d.resize ((size_t) tauMax + 2);
    double energy = 0;
    for (int i = 0; i < W; ++i) energy += x[i] * x[i];
    if (energy / W < 1.0e-7) return 0;   // silencio (~ -70 dBFS)

    d[0] = 1;
    double running = 0;
    for (int tau = 1; tau <= tauMax; ++tau)
    {
        double s = 0;
        for (int i = 0; i < len; ++i) { const float df = x[i] - x[i + tau]; s += df * df; }
        running += s;
        d[(size_t) tau] = running > 0 ? (float) (s * tau / running) : 1.0f;
    }
    int best = -1;
    for (int tau = tauMin; tau < tauMax; ++tau)
        if (d[(size_t) tau] < 0.15f)
        {
            while (tau + 1 < tauMax && d[(size_t) tau + 1] < d[(size_t) tau]) ++tau;
            best = tau; break;
        }
    if (best < 0) return 0;
    const float a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1];
    const float den = a - 2 * b + c;
    const float shift = std::abs (den) > 1e-9f ? 0.5f * (a - c) / den : 0.0f;
    return (float) (rate / (best + juce::jlimit (-1.0f, 1.0f, shift)));
}

void MeridianProcessor::updateAnalysis()
{
    // vaciar el FIFO en la ventana deslizante
    int s1, n1, s2, n2;
    const int avail = fifo.getNumReady();
    fifo.prepareToRead (avail, s1, n1, s2, n2);
    const int W = (int) window.size();
    const int k = n1 + n2;
    if (scratch.size() < (size_t) juce::jmax (W, k)) scratch.resize ((size_t) juce::jmax (W, k));
    std::copy (fifoBuf.begin() + s1, fifoBuf.begin() + s1 + n1, scratch.begin());
    std::copy (fifoBuf.begin() + s2, fifoBuf.begin() + s2 + n2, scratch.begin() + n1);
    fifo.finishedRead (k);
    // ventana deslizante: desplazar una vez por bloque
    const int take = juce::jmin (k, W);
    const float* src = scratch.data() + (k - take);
    if (windowFill + take <= W) { std::copy (src, src + take, window.begin() + windowFill); windowFill += take; }
    else
    {
        const int keep = W - take;
        std::memmove (window.data(), window.data() + (windowFill - keep), sizeof (float) * (size_t) keep);
        std::copy (src, src + take, window.begin() + keep);
        windowFill = W;
    }
    if (windowFill < W) return;

    const int md = params.index (mode);
    const float minHz = md == 2 ? 30.0f : md == 1 ? 70.0f : 30.0f;
    const float maxHz = md == 2 ? 400.0f : md == 1 ? 1400.0f : 1500.0f;
    if (scratch.size() < (size_t) W) scratch.resize ((size_t) W);
    const float f0 = detectPitch (window.data(), W, dsRate, minHz, maxHz, scratch);
    const double ref = params.value (cal);
    if (f0 > 0)
    {
        const double midi = 69.0 + 12.0 * std::log2 (f0 / ref);
        const int nearest = (int) std::lround (midi);
        freq = f0; cents = (float) ((midi - nearest) * 100.0);
        note = ((nearest % 12) + 12) % 12; valid = true; silentFrames = 0;
        shownCents = shownCents + 0.5f * (cents - shownCents);
    }
    else if (++silentFrames > 6)
    {
        valid = false; note = -1;
        shownCents *= 0.85f;   // la aguja vuelve al centro despacio
    }
}

void MeridianProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
    f.extra[0] = shownCents;
    f.extra[1] = (float) note;
    f.extra[2] = valid ? 1.0f : 0.0f;
    f.extra[3] = freq;
    f.extra[4] = (float) params.value (cal);
}
} // namespace rs
