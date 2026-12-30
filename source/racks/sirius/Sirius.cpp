#include "Sirius.h"

namespace rs
{
float SiriusProcessor::shape (float u, float d, int t) noexcept
{
    // pares: curva par (~ d u^2 / 2 para señales chicas, ~|u| para grandes); impares: lo que tanh le quita a u
    const float ev = (std::sqrt (1.0f + d * d * u * u) - 1.0f) / d;
    const float od = u - std::tanh (d * u) / d;
    return t == even ? ev : t == odd ? od * 2.0f : 0.5f * ev + od;
}

void SiriusProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    const double aa = fs * 0.2, top = fs * 0.4;
    for (auto& c : ch)
    {
        c.aa1.lowpass (fs, aa, 0.5412); c.aa2.lowpass (fs, aa, 1.3066);
        c.postLp.lowpass (fs, top, 0.7071);
    }
    airC.set (dsp::SvfShape::highShelf, fs, juce::jmin (12000.0, fs * 0.4), 0.7071, 3.0);
    for (auto* r : { &amtR, &bassR, &outR, &airR }) r->prepare (fs, 20.0);
    amtR.reset ((float) params.value (amount) * 0.01f);
    bassR.reset ((float) params.value (bass) * 0.01f);
    outR.reset (dbToGain (params.value (output)));
    airR.reset (params.on (air) ? 1.0f : 0.0f);
    lastTune = -1;
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void SiriusProcessor::reset()
{
    for (auto& c : ch) c.reset();
}

void SiriusProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    const double tf = params.value (tune);
    const bool lo = params.on (low);
    if (tf != lastTune || lo != lastLow)
    {
        const double fb = lo ? 60.0 : 100.0;
        for (auto& c : ch)
        {
            c.hp1.highpass (fs, tf, 0.5412); c.hp2.highpass (fs, tf, 1.3066);
            c.post.highpass (fs, tf, 0.7071);
            c.bLp1.lowpass (fs, fb, 0.5412); c.bLp2.lowpass (fs, fb, 1.3066);
            c.bHp.highpass (fs, fb * 1.5, 0.7071);
            c.bLp.lowpass (fs, fb * 5.0, 0.7071);
        }
        lastTune = tf; lastLow = lo;
    }
    const int t = juce::jlimit (0, 2, params.index (mode));
    const float d = 0.5f + 4.5f * (float) params.value (drive) * 0.01f;
    const bool solo = params.on (listen);
    amtR.set ((float) params.value (amount) * 0.01f);
    bassR.set ((float) params.value (bass) * 0.01f);
    outR.set (dbToGain (params.value (output)));
    airR.set (params.on (air) ? 1.0f : 0.0f);
    const float att = dsp::coefForMs (1.0, fs), rel = dsp::coefForMs (40.0, fs);
    const float attB = dsp::coefForMs (5.0, fs), relB = dsp::coefForMs (120.0, fs);
    // ganancia del generador: con DRIVE al medio y AMOUNT 100 % los armonicos quedan ~10 dB debajo de la banda
    const float hfGain = 1.6f / d, bassGain = 2.0f / 3.0f;

    for (int i = 0; i < n; ++i)
    {
        const float amt = amtR.next(), bs = bassR.next(), g = outR.next(), aw = airR.next();
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c];
            const float x = dsp::sanitize (io.getSample (c, i));
            float added = 0.0f;
            // agudos
            const float hf = s.aa2.process (s.aa1.process (s.hp2.process (s.hp1.process (x))));
            const float a = std::abs (hf);
            s.env = a > s.env ? att * s.env + (1 - att) * a : rel * s.env + (1 - rel) * a;
            if (amt > 0.0f && s.env > 1.0e-7f)
            {
                const float u = juce::jlimit (-2.0f, 2.0f, hf / s.env);
                const float h = s.env * shape (u, d, t) * hfGain;
                added += amt * s.postLp.process (s.post.process (h));
            }
            // graves
            if (bs > 0.0f)
            {
                const float b = s.bLp2.process (s.bLp1.process (x));
                const float ab = std::abs (b);
                s.envB = ab > s.envB ? attB * s.envB + (1 - attB) * ab : relB * s.envB + (1 - relB) * ab;
                if (s.envB > 1.0e-7f)
                {
                    const float u = juce::jlimit (-2.0f, 2.0f, b / s.envB);
                    const float h = s.envB * shape (u, 3.0f, both) * 2.0f;
                    added += bs * (s.bLp.process (s.bHp.process (h)) + bassGain * 0.5f * b);
                }
            }
            float y = solo ? added : x + added;
            if (aw > 0.0f) { const float sh = s.airS.process (airC, y); y += aw * (sh - y); }
            io.setSample (c, i, dsp::sanitize (y * g));
        }
    }
    for (auto& s : ch)
    {
        for (auto* b : { &s.hp1, &s.hp2, &s.aa1, &s.aa2, &s.post, &s.postLp, &s.bLp1, &s.bLp2, &s.bHp, &s.bLp }) b->sanitizeState();
        s.airS.sanitize();
    }
    outMeter.process (io, n);
}

void SiriusProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
}
} // namespace rs
