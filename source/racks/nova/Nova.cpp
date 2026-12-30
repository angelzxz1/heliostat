#include "Nova.h"

namespace rs
{
float NovaProcessor::clip (float x, float c, float s) noexcept
{
    const float a = std::abs (x);
    const float t = c * (1.0f - 0.5f * juce::jlimit (0.0f, 1.0f, s));   // inicio de la rodilla (hasta -6 dB)
    if (a <= t) return x;
    const float room = c - t;
    if (room <= 1.0e-9f) return std::copysign (c, x);
    return std::copysign (t + room * std::tanh ((a - t) / room), x);
}

void NovaProcessor::prepare (double sampleRate, int block, int)
{
    fs = sampleRate;
    maxBlock = juce::jmax (1, block);
    os = std::make_unique<juce::dsp::Oversampling<float>> (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    os->initProcessing ((size_t) maxBlock);
    latency = (int) std::lround (os->getLatencyInSamples());
    for (auto& d : plainDelay) d.prepare (latency + 8);
    inRamp.prepare (fs, 20.0); outRamp.prepare (fs, 20.0); ceilRamp.prepare (fs, 20.0);
    inRamp.reset (dbToGain (params.value (input)));
    outRamp.reset (params.on (match) ? 1.0f / dbToGain (params.value (input)) : 1.0f);
    ceilRamp.reset (dbToGain (params.value (ceiling)));
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void NovaProcessor::reset()
{
    if (os) os->reset();
    for (auto& d : plainDelay) d.reset();
}

void NovaProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    for (int start = 0; start < n; start += maxBlock)
    {
        float* part[2] = { ch[0] + start, ch[1] + start };
        processChunk (part, juce::jmin (maxBlock, n - start));
    }
    outMeter.process (io, n);
}

void NovaProcessor::clipBlock (float* const* x, int numCh, int n, float c, float s, bool linked, bool removed, float& peakIn, float& peakOut) noexcept
{
    for (int i = 0; i < n; ++i)
    {
        if (linked && numCh == 2)
        {
            const float a = juce::jmax (std::abs (x[0][i]), std::abs (x[1][i]));
            const float g = a > 1.0e-12f ? std::abs (clip (a, c, s)) / a : 1.0f;
            peakIn = juce::jmax (peakIn, a); peakOut = juce::jmax (peakOut, a * g);
            const float k = removed ? 1.0f - g : g;   // DELTA: lo que se quita
            x[0][i] *= k; x[1][i] *= k;
        }
        else
            for (int k = 0; k < numCh; ++k)
            {
                const float v = x[k][i], y = clip (v, c, s);
                peakIn = juce::jmax (peakIn, std::abs (v)); peakOut = juce::jmax (peakOut, std::abs (y));
                x[k][i] = removed ? v - y : y;
            }
    }
}

void NovaProcessor::processChunk (float* const* ch, int n)
{
    const float gIn = dbToGain (params.value (input));
    inRamp.set (gIn);
    outRamp.set (params.on (match) ? 1.0f / gIn : 1.0f);
    ceilRamp.set (dbToGain (params.value (ceiling)));
    const float s = (float) params.value (soft) * 0.01f;
    const bool linked = params.on (link), useOs = params.on (overs), listenDelta = params.on (delta);

    for (int i = 0; i < n; ++i)
    {
        const float g = inRamp.next();
        ch[0][i] *= g; ch[1][i] *= g;
    }
    // el techo cambia despacio: se usa su valor al final del bloque
    const float ceil = ceilRamp.skip (n);
    float pin = 0, pout = 0;
    if (useOs)
    {
        juce::dsp::AudioBlock<float> block (const_cast<float**> (ch), 2, (size_t) n);
        auto up = os->processSamplesUp (block);
        float* u[2] = { up.getChannelPointer (0), up.getChannelPointer (1) };
        clipBlock (u, 2, (int) up.getNumSamples(), ceil, s, linked, listenDelta, pin, pout);
        os->processSamplesDown (block);
    }
    else
    {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i) ch[c][i] = plainDelay[c].process (ch[c][i], latency);
        clipBlock (ch, 2, n, ceil, s, linked, listenDelta, pin, pout);
    }
    if (pin > 1.0e-9f && pout > 1.0e-9f) grMeter.push (20.0f * std::log10 (pin / pout));

    for (int i = 0; i < n; ++i)
    {
        const float og = outRamp.next();
        for (int c = 0; c < 2; ++c)
        {
            ch[c][i] = dsp::sanitize (ch[c][i] * og);
        }
    }
}

void NovaProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
    f.gr = grMeter.take();
}
} // namespace rs
