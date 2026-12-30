#include "Lyra.h"

namespace rs
{
namespace
{
struct Range { double fmin, fmax; };
constexpr Range ranges[] = { { 55.0, 500.0 }, { 75.0, 900.0 }, { 140.0, 1400.0 } };
constexpr double lowestHz = 55.0;
}

int LyraProcessor::nearestAllowed (double midi, int mask, int previous) noexcept
{
    if ((mask & 0xfff) == 0) mask = 0xfff;
    const auto ok = [mask] (int m) { return (mask >> (((m % 12) + 12) % 12)) & 1; };
    int best = -1; double bestD = 1e9;
    const int c = (int) std::lround (midi);
    for (int m = c - 6; m <= c + 6; ++m)
        if (ok (m) && std::abs (midi - m) < bestD) { bestD = std::abs (midi - m); best = m; }
    // histeresis: la nota anterior sigue mientras no quede claramente mas lejos
    if (previous >= 0 && ok (previous) && std::abs (midi - previous) < bestD + 0.15) return previous;
    return best;
}

void LyraProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    tracker.prepare (fs, lowestHz);

    const int pMax = (int) std::ceil (fs / lowestHz);
    latency = (int) std::ceil (0.75 * pMax) + 8;
    for (int c = 0; c < 2; ++c) { line[c].prepare (2 * latency + pMax + 16); dryLine[c].prepare (latency + 8); }
    mixR.prepare (fs, 20.0); mixR.reset ((float) params.value (mix) * 0.01f);
    outR.prepare (fs, 20.0); outR.reset (dbToGain (params.value (output)));
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void LyraProcessor::reset()
{
    tracker.reset();
    period = 0; target = -1; heldSec = 0;
    corr = corrFrom = corrTo = 0; corrStep = 0; corrLen = juce::jmax (1, (int) std::lround (tracker.hopSeconds() * fs));
    for (int c = 0; c < 2; ++c) { line[c].reset(); dryLine[c].reset(); }
    dA = dB = latency; xf = false; xfPos = xfLen = 0;
    inHz.store (0.0f); outHz.store (0.0f); targetNote.store (-1.0f); corrCents.store (0.0f);
}

void LyraProcessor::detect()
{
    const double hopSec = tracker.hopSeconds();
    const double refHz = params.value (ref);
    int mask = 0;
    for (int k = 0; k < 12; ++k) if (params.on (nC + k)) mask |= 1 << k;

    float desired = 0;
    if (tracker.period() > 0)
    {
        period = tracker.period();
        const double hz = fs / period;
        const double midi = 69.0 + 12.0 * std::log2 (hz / refHz);
        const int t = nearestAllowed (midi, mask, target);
        heldSec = t == target ? heldSec + hopSec : 0.0;
        target = t;
        const double dev = midi - t;
        const double flexSt = params.value (flex) * 0.01;
        desired = std::abs (dev) <= flexSt ? 0.0f : (float) -dev;
        desired *= (float) (params.value (amount) * 0.01);
        inHz.store ((float) hz, std::memory_order_relaxed);
        targetNote.store ((float) t, std::memory_order_relaxed);
    }
    else
    {
        period = 0; target = -1; heldSec = 0;
        inHz.store (0.0f, std::memory_order_relaxed);
        targetNote.store (-1.0f, std::memory_order_relaxed);
    }

    // RETUNE (con HUMANIZE alargandolo en notas sostenidas)
    const double hum = params.value (humanize) * 0.01;
    const double tauMs = params.value (speed) * (1.0 + 4.0 * hum * juce::jmin (1.0, heldSec / 0.25));
    const float a = tauMs <= 0.01 ? 0.0f : (float) std::exp (-hopSec * 1000.0 / tauMs);
    corrFrom = corr;
    corrTo = a * corrTo + (1 - a) * desired;
    corrStep = 0; corrLen = juce::jmax (1, (int) std::lround (hopSec * fs));
    corrCents.store (corrTo * 100.0f, std::memory_order_relaxed);
}

void LyraProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    mixR.set ((float) params.value (mix) * 0.01f);
    outR.set (dbToGain (params.value (output)));
    const float trans = (float) std::lround (params.value (transpose));
    const int rg = juce::jlimit (0, 2, params.index (range));
    tracker.setRange (ranges[rg].fmin, ranges[rg].fmax);
    const double pMax = fs / lowestHz;

    for (int i = 0; i < n; ++i)
    {
        // --- deteccion ---
        if (tracker.push (0.5f * (ch[0][i] + ch[1][i]))) detect();
        if (corrStep < corrLen) { ++corrStep; corr = corrFrom + (corrTo - corrFrom) * (float) corrStep / (float) corrLen; }

        // --- desplazamiento ---
        const double r = std::exp2 ((double) (corr + trans) / 12.0);
        const double P = juce::jlimit (16.0, pMax, period > 0 ? (double) period : 0.008 * fs);
        for (int c = 0; c < 2; ++c) { line[c].push (ch[c][i]); }
        dA += 1.0 - r;
        if (xf) dB += 1.0 - r;
        else if (dA < latency - 0.5 * P || dA > latency + 0.5 * P)
        {
            // salto de un periodo exacto (o varios si el periodo cambio mucho), con fundido
            dB = dA;
            while (dB < latency - 0.5 * P) dB += P;
            while (dB > latency + 0.5 * P) dB -= P;
            const double slope = juce::jmax (1.0e-3, std::abs (1.0 - r));
            xfLen = (int) juce::jlimit (16.0, 0.5 * P, 0.25 * P / slope);
            xfPos = 0; xf = true;
        }
        dA = juce::jlimit (2.0, 2.0 * latency + pMax, dA);
        dB = juce::jlimit (2.0, 2.0 * latency + pMax, dB);

        const float mx = mixR.next(), og = outR.next();
        float w = 0;
        if (xf) { w = 0.5f - 0.5f * std::cos ((float) dsp::pi * (float) ++xfPos / (float) xfLen); }
        for (int c = 0; c < 2; ++c)
        {
            float y = line[c].readHermite ((float) dA);
            if (xf) y += w * (line[c].readHermite ((float) dB) - y);
            const float d = dryLine[c].process (ch[c][i], latency);
            ch[c][i] = dsp::sanitize ((d + mx * (y - d)) * og);
        }
        if (xf && xfPos >= xfLen) { dA = dB; xf = false; }
    }
    outHz.store (period > 0 ? (float) (fs / period * std::exp2 ((double) (corr + trans) / 12.0)) : 0.0f, std::memory_order_relaxed);
    outMeter.process (io, n);
}

void LyraProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
    f.extra[0] = inHz.load (std::memory_order_relaxed);
    f.extra[1] = outHz.load (std::memory_order_relaxed);
    f.extra[2] = targetNote.load (std::memory_order_relaxed);
    f.extra[3] = corrCents.load (std::memory_order_relaxed);
    f.extra[4] = (float) params.value (ref);
}
} // namespace rs
