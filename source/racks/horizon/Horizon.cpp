#include "Horizon.h"
#include <complex>

namespace rs
{
void HorizonProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    for (int i = 0; i < numF; ++i)
    {
        sm[i * 2].prepare (fs, 50.0, sub);      // frecuencias: 50 ms
        sm[i * 2 + 1].prepare (fs, 20.0, sub);  // ganancias: 20 ms
    }
    outRamp.prepare (fs, 20.0); inRamp.prepare (fs, 5.0);
    outRamp.reset (dbToGain (params.value (output)));
    inRamp.reset (params.on (eqIn) ? 1.0f : 0.0f);
    inMeter.prepare (fs); outMeter.prepare (fs);
    updateCoefficients (true);
    reset();
}

void HorizonProcessor::reset()
{
    for (auto& f : filt) for (auto& b : f) b.reset();
}

void HorizonProcessor::updateCoefficients (bool snap)
{
    auto smooth = [&] (int idx, float target) { if (snap) sm[idx].reset (target); return sm[idx].tick (target); };
    const double lpfMax = fs * 0.45;

    // HPF / LPF 12 dB/oct (Butterworth)
    enabled[fHp] = ! params.off (hpf);
    { const float f = smooth (fHp * 2, enabled[fHp] ? (float) params.value (hpf) : 10.0f); for (auto& b : filt[fHp]) b.highpass (fs, f, 0.7071); }
    enabled[fLp] = ! params.off (lpf);
    { const float f = smooth (fLp * 2, enabled[fLp] ? (float) juce::jmin (lpfMax, params.value (lpf)) : (float) lpfMax); for (auto& b : filt[fLp]) b.lowpass (fs, f, 0.7071); }

    const bool lowShelf = params.on (lowShape), highShelf = params.on (highShape);
    const float qLo = params.on (lomidQ) ? 2.5f : 0.7f, qHi = params.on (himidQ) ? 2.5f : 0.7f;

    auto band = [&] (int fi, int gainP, int freqP, int shape, float q)
    {
        const float f = smooth (fi * 2, (float) params.value (freqP));
        const float g = smooth (fi * 2 + 1, (float) params.value (gainP));
        for (auto& b : filt[fi])
        {
            if (shape < 0)      b.lowShelf (fs, f, 0.7, g);
            else if (shape > 0) b.highShelf (fs, f, 0.7, g);
            else                b.peak (fs, f, q, g);
        }
        enabled[fi] = true;
    };
    band (fLow,   lowGain,   lowFreq,   lowShelf ? -1 : 0, 0.7f);
    band (fLoMid, lomidGain, lomidFreq, 0, qLo);
    band (fHiMid, himidGain, himidFreq, 0, qHi);
    band (fHigh,  highGain,  highFreq,  highShelf ? 1 : 0, 0.7f);
}

void HorizonProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    outRamp.set (dbToGain (params.value (output)));
    inRamp.set (params.on (eqIn) ? 1.0f : 0.0f);   // EQ IN apagado = bypass completo (con fundido)

    for (int start = 0; start < n; start += sub)
    {
        const int len = juce::jmin (sub, n - start);
        updateCoefficients (false);
        for (int i = start; i < start + len; ++i)
        {
            const float wet = inRamp.next(), og = outRamp.next();
            for (int c = 0; c < 2; ++c)
            {
                const float x = ch[c][i];
                float y = x;
                for (int f = 0; f < numF; ++f)
                    if (enabled[f]) y = filt[f][c].process (y);
                ch[c][i] = dsp::sanitize (x + wet * (y * og - x));
            }
        }
    }
    for (auto& f : filt) for (auto& b : f) b.sanitizeState();
    outMeter.process (io, n);
}

double HorizonProcessor::magnitudeDb (double freq) const
{
    const double w = 2 * dsp::pi * freq / fs;
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
    double db = 0;
    for (int f = 0; f < numF; ++f)
    {
        if (! enabled[f]) continue;
        const auto& b = filt[f][0];
        const auto num = (double) b.b0 + (double) b.b1 * z1 + (double) b.b2 * z2;
        const auto den = 1.0 + (double) b.a1 * z1 + (double) b.a2 * z2;
        db += 20 * std::log10 (std::abs (num / den));
    }
    return db + params.value (output);
}

void HorizonProcessor::getMeters (MeterFrame& f) { fillLevels (inMeter, outMeter, f); }
} // namespace rs
