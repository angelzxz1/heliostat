#include "Aurora.h"

namespace rs
{
double AuroraProcessor::syncedHz (double bpm, float pos) noexcept
{
    static const double beats[] = { 4.0, 2.0, 1.0, 0.5, 0.25 };
    const int zone = juce::jlimit (0, 4, (int) (pos * 5.0f));
    return juce::jlimit (20.0, 400.0, bpm) / 60.0 / beats[zone];
}

void AuroraProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    for (auto& d : dl) d.prepare ((int) (0.03 * fs) + 8);
    mixRamp.prepare (fs, 20.0); depthRamp.prepare (fs, 20.0);
    mixRamp.reset ((float) params.value (mix) * 0.01f);
    depthRamp.reset ((float) params.value (depth) * 0.01f);
    for (auto& b : bbdF) b.setCutoff (fs, 8000.0);
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void AuroraProcessor::reset()
{
    for (auto& d : dl) d.reset();
    for (auto& s : apState) std::fill (std::begin (s), std::end (s), 0.0f);
    phFb[0] = phFb[1] = flFb[0] = flFb[1] = 0;
    for (auto& f : toneF) f.reset();
    for (auto& f : bbdF) f.reset();
}

void AuroraProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext& ctx)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    const int t = params.index (type_);
    const bool st = params.on (stereo), vint = params.on (vintage), wetOnly = params.on (wet);
    const double hz = params.on (sync) ? syncedHz (ctx.bpm, params.pos (rate)) : params.value (rate);
    const double inc = hz / fs;
    const float fbk = (float) params.value (feedback) * 0.01f;
    for (auto& f : toneF) f.setCutoff (fs, params.value (tone));
    mixRamp.set (wetOnly ? 1.0f : (float) params.value (mix) * 0.01f);
    depthRamp.set ((float) params.value (depth) * 0.01f);
    const float msToS = (float) (fs * 0.001);

    for (int i = 0; i < n; ++i)
    {
        phase += inc; if (phase >= 1.0) phase -= 1.0;
        const float dep = depthRamp.next(), mx = mixRamp.next();
        for (int c = 0; c < 2; ++c)
        {
            const double ph = phase + (c == 1 && st ? 0.25 : 0.0);   // STEREO: 90 grados
            const float lfo = (float) std::sin (2.0 * dsp::pi * ph);
            const float x = ch[c][i];
            float y = x;
            switch (t)
            {
                case 0: // CHO: 2 voces, 7-20 ms
                {
                    dl[c].push (x + flFb[c] * fbk * 0.25f);
                    const float lfo2 = (float) std::sin (2.0 * dsp::pi * (ph + 0.33));
                    const float d1 = (13.5f + 6.5f * dep * lfo) * msToS;
                    const float d2 = (13.5f - 6.5f * dep * lfo2) * msToS;
                    y = 0.5f * (dl[c].readLinear (d1) + dl[c].readLinear (d2));
                    flFb[c] = y;
                    break;
                }
                case 1: // PHA: 6 all-pass de primer orden
                {
                    const float fc = 300.0f * std::pow (12.0f, 0.5f + 0.5f * lfo * dep);
                    const float tn = std::tan ((float) dsp::pi * juce::jmin (fc, (float) fs * 0.45f) / (float) fs);
                    const float a = (tn - 1.0f) / (tn + 1.0f);
                    float v = x + phFb[c] * fbk;
                    for (int k = 0; k < 6; ++k)
                    {
                        const float o = a * v + apState[c][k];
                        apState[c][k] = v - a * o;
                        v = o;
                    }
                    phFb[c] = dsp::sanitize (v);
                    y = v;
                    break;
                }
                case 2: // FLG: 0.5-8 ms con realimentacion
                {
                    const float d = (0.5f + 7.5f * (0.5f + 0.5f * lfo) * dep) * msToS;
                    const float tap = dl[c].readLinear (juce::jmax (1.0f, d));
                    dl[c].push (dsp::sanitize (x + tap * fbk));
                    y = tap;
                    break;
                }
                default: // TRM
                    y = x * (1.0f - dep * (0.5f + 0.5f * lfo));
                    break;
            }
            if (vint && t != 3)
                y = bbdF[c].lp (dsp::softClip (y * 1.1f) / 1.1f) + (rng.nextFloat() - 0.5f) * 2.0e-5f;
            y = toneF[c].lp (y);
            // en tremolo la senal modulada sustituye a la seca (MIX = profundidad aparente)
            ch[c][i] = dsp::sanitize (x * (1.0f - mx) + y * mx);
        }
    }
    outMeter.process (io, n);
}

void AuroraProcessor::getMeters (MeterFrame& f) { fillLevels (inMeter, outMeter, f); }
} // namespace rs
