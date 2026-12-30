#include "Gemini.h"

namespace rs
{
namespace
{
// por voz: signo y escala de la desafinacion, retardo = DELAY * k + extra (ms), panorama (-1 izq … +1 der)
struct VoiceDef { float detune, delayK, delayMs, pan, humanOff; };
constexpr VoiceDef voiceDefs[GeminiProcessor::maxVoices] = {
    { +1.0f, 1.0f, 1.0f, -1.0f, 0.0f },
    { -1.0f, 1.3f, 3.0f, +1.0f, 1.7f },
    { +0.5f, 1.6f, 6.0f, -0.5f, 3.1f },
    { -0.5f, 1.9f, 9.0f, +0.5f, 4.6f },
};
}

void GeminiProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    window = (float) (0.040 * fs);
    // retardo maximo: 40 ms * 1.9 + 9 ms + humano 2 ms + ventana 40 ms
    line.prepare ((int) (0.13 * fs) + 16);
    hp.highpass (fs, 120.0, 0.7071);
    for (auto* r : { &centsR, &delayR, &widthR, &mixR, &extraR, &hpfR }) r->prepare (fs, 30.0);
    centsR.reset ((float) params.value (detune));
    delayR.reset ((float) params.value (delay));
    widthR.reset ((float) params.value (width) * 0.01f);
    mixR.reset (params.on (wet) ? 1.0f : (float) params.value (mix) * 0.01f);
    extraR.reset (params.on (voices4) ? 1.0f : 0.0f);
    hpfR.reset (params.on (hpf) ? 1.0f : 0.0f);
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void GeminiProcessor::reset()
{
    line.reset(); hp.reset();
    for (auto& p : ph) p = 0.0;
    humanPhase = 0;
}

void GeminiProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* L = io.getWritePointer (0);
    float* R = io.getWritePointer (1);
    centsR.set ((float) params.value (detune));
    delayR.set ((float) params.value (delay));
    widthR.set ((float) params.value (width) * 0.01f);
    mixR.set (params.on (wet) ? 1.0f : (float) params.value (mix) * 0.01f);
    extraR.set (params.on (voices4) ? 1.0f : 0.0f);
    hpfR.set (params.on (hpf) ? 1.0f : 0.0f);
    const bool hum = params.on (human);
    const float msToS = (float) (fs * 0.001);
    const double hInc = 1.0 / fs;

    for (int i = 0; i < n; ++i)
    {
        const float cents = centsR.next(), dly = delayR.next(), w = widthR.next(), mx = mixR.next();
        const float extra = extraR.next(), hpMix = hpfR.next();
        const float mono = 0.5f * (L[i] + R[i]);
        const float hpd = hp.process (mono);
        line.push (mono + hpMix * (hpd - mono));
        humanPhase += hInc;

        float wl = 0, wr = 0;
        for (int v = 0; v < maxVoices; ++v)
        {
            const auto& d = voiceDefs[v];
            const float gain = v < 2 ? 1.0f : extra;
            if (gain <= 0.0f) continue;
            float c = cents * d.detune, extraMs = 0.0f;
            if (hum)   // deriva lenta e irregular (dos senos de periodos no relacionados)
            {
                const double t = humanPhase * 2.0 * dsp::pi;
                c *= 1.0f + 0.25f * (float) std::sin (0.23 * t + d.humanOff);
                extraMs = 1.0f + (float) std::sin (0.37 * t + 2.0 * d.humanOff);
            }
            const double ratio = std::exp2 ((double) c / 1200.0);
            ph[v] += (1.0 - ratio) / window;
            ph[v] -= std::floor (ph[v]);
            const float base = (dly * d.delayK + d.delayMs + extraMs) * msToS;
            const float a = (float) ph[v], b = a + 0.5f - (a >= 0.5f ? 1.0f : 0.0f);
            const float ga = std::sin ((float) dsp::pi * a), gb = std::sin ((float) dsp::pi * b);
            const float y = ga * ga * line.readLinear (base + window * a) + gb * gb * line.readLinear (base + window * b);
            const float th = (juce::jlimit (-1.0f, 1.0f, d.pan * w) + 1.0f) * 0.25f * (float) dsp::pi;
            wl += gain * y * std::cos (th); wr += gain * y * std::sin (th);
        }
        const float norm = 1.0f / (1.0f + 0.4f * extra);   // con cuatro voces el total no sube tanto
        wl *= norm * 1.4142f * 0.7071f; wr *= norm * 1.4142f * 0.7071f;
        L[i] = dsp::sanitize (L[i] + mx * (wl - L[i]));
        R[i] = dsp::sanitize (R[i] + mx * (wr - R[i]));
    }
    hp.sanitizeState();
    if (humanPhase > 1.0e5) humanPhase = std::fmod (humanPhase, 1000.0);
    outMeter.process (io, n);
}

void GeminiProcessor::getMeters (MeterFrame& f) { fillLevels (inMeter, outMeter, f); }
} // namespace rs
