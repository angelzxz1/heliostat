#include "Dusk.h"

namespace rs
{
void DuskProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    lookSamples = juce::jmax (1, (int) std::lround (0.002 * fs));
    for (int c = 0; c < 2; ++c) { audioDelay[c].prepare (lookSamples + 4); detDelay[c].prepare (lookSamples + 4); }
    freqSm.prepare (fs, 50.0, 32);
    freqSm.reset ((float) params.value (freq));
    mixRamp.prepare (fs, 20.0);
    mixRamp.reset ((float) params.value (mix) * 0.01f);
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void DuskProcessor::reset()
{
    for (int c = 0; c < 2; ++c)
    {
        detHp[c].reset(); splitHp[c].reset(); audioDelay[c].reset(); detDelay[c].reset();
        env[c] = 0; grDb[c] = 0;
    }
}

void DuskProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    const float thr = (float) params.value (threshold), rng = (float) params.value (range);
    const bool split = params.index (band) == 1, lis = params.on (listen), linked = params.on (link), useLook = params.on (look);
    const float att = dsp::coefForMs (0.5, fs), rel = dsp::coefForMs (40.0, fs), envRel = dsp::coefForMs (5.0, fs);
    const float ratio = 4.0f;
    mixRamp.set ((float) params.value (mix) * 0.01f);

    float blockGr = 0;
    for (int start = 0; start < n; start += 32)
    {
        const int len = juce::jmin (32, n - start);
        const float f = freqSm.tick ((float) params.value (freq));
        for (int c = 0; c < 2; ++c) { detHp[c].highpass (fs, f, 0.7071); splitHp[c].highpass (fs, f, 0.7071); }

        for (int i = start; i < start + len; ++i)
        {
            float target[2];
            for (int c = 0; c < 2; ++c)
            {
                // detector en la banda por encima de FREQ (12 dB/oct)
                const float d = detDelay[c].process (std::abs (detHp[c].process (ch[c][i])), useLook ? 0 : lookSamples);
                env[c] = d > env[c] ? d : d + envRel * (env[c] - d);
                const float lv = (float) dsp::LevelMeter::gainToDbF (env[c]);
                target[c] = lv > thr ? juce::jmin (rng, (lv - thr) * (1.0f - 1.0f / ratio)) : 0.0f;
            }
            if (linked) target[0] = target[1] = juce::jmax (target[0], target[1]);

            const float mx = mixRamp.next();
            for (int c = 0; c < 2; ++c)
            {
                grDb[c] = target[c] > grDb[c] ? target[c] + att * (grDb[c] - target[c]) : target[c] + rel * (grDb[c] - target[c]);
                const float g = dbToGain (-grDb[c]);
                const float x = audioDelay[c].process (ch[c][i], lookSamples);
                const float hi = splitHp[c].process (x);   // division complementaria: lo = x - hi
                float y;
                if (lis)        y = hi;                    // LISTEN: solo la banda detectada
                else if (split) y = (x - hi) + hi * g;
                else            y = x * g;
                ch[c][i] = dsp::sanitize (lis ? y : x + mx * (y - x));
                blockGr = juce::jmax (blockGr, grDb[c]);
            }
        }
    }
    for (int c = 0; c < 2; ++c) { detHp[c].sanitizeState(); splitHp[c].sanitizeState(); }
    grMeter.push (blockGr);
    outMeter.process (io, n);
}

void DuskProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
    f.gr = grMeter.take();
}
} // namespace rs
