#include "Comet.h"

namespace rs
{
float CometProcessor::softClip (float x) noexcept
{
    // lineal hasta -3 dBFS; por encima una rodilla suave que no pasa de 1.0
    constexpr float k = 0.7071f, room = 1.0f - k;
    const float a = std::abs (x);
    if (a <= k) return x;
    return std::copysign (k + room * std::tanh ((a - k) / room), x);
}

void CometProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    for (auto* r : { &atkRamp, &susRamp, &mixRamp, &outRamp }) r->prepare (fs, 20.0);
    atkRamp.reset ((float) params.value (attack) * 0.01f);
    susRamp.reset ((float) params.value (sustain) * 0.01f);
    mixRamp.reset ((float) params.value (mix) * 0.01f);
    outRamp.reset (dbToGain (params.value (output)));
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void CometProcessor::reset()
{
    for (auto& e : env) e = Env();
}

void CometProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    const bool slow = params.index (speed) == 1;
    const bool doClip = params.on (clip), listenDiff = params.on (diff), linked = params.on (link);
    atkRamp.set ((float) params.value (attack) * 0.01f);
    susRamp.set ((float) params.value (sustain) * 0.01f);
    mixRamp.set ((float) params.value (mix) * 0.01f);
    outRamp.set (dbToGain (params.value (output)));

    // envolventes de pico: ataque / caida por coeficiente (SPEED alarga todo)
    const float aFast = dsp::coefForMs (slow ? 1.0 : 0.2, fs), aSlow = dsp::coefForMs (slow ? 60.0 : 20.0, fs);
    const float rAttackEnv = dsp::coefForMs (slow ? 200.0 : 80.0, fs);
    const float rFast = dsp::coefForMs (slow ? 60.0 : 25.0, fs), rSlow = dsp::coefForMs (slow ? 900.0 : 350.0, fs);
    const float gSmooth = dsp::coefForMs (0.3, fs);
    const float gate = dbToGain (-65.0);   // por debajo no se realza la cola: el ruido de fondo no sube
    auto follow = [] (float& e, float x, float up, float down) { e = x > e ? x + up * (e - x) : x + down * (e - x); };

    float blockMax = 0, blockSigned = 0;
    for (int i = 0; i < n; ++i)
    {
        const float am = atkRamp.next(), sm = susRamp.next(), mx = mixRamp.next(), og = outRamp.next();
        const float det[2] = { std::abs (ch[0][i]), std::abs (ch[1][i]) };
        const float dl = juce::jmax (det[0], det[1]);
        for (int c = 0; c < 2; ++c)
        {
            auto& e = env[c];
            const float d = linked ? dl : det[c];
            follow (e.fastA, d, aFast, rAttackEnv);
            // la lenta sigue a la rapida (no a la señal): cuando el sonido cae, la distancia se cierra
            follow (e.slowA, e.fastA, aSlow, rAttackEnv);
            follow (e.fastR, d, aFast, rFast);
            follow (e.slowR, d, aFast, rSlow);
            constexpr float tiny = 1.0e-9f;
            const float tr = juce::jlimit (0.0f, 24.0f, 20.0f * std::log10 ((e.fastA + tiny) / (e.slowA + tiny)));
            const float su = e.slowR > gate ? juce::jlimit (0.0f, 24.0f, 20.0f * std::log10 ((e.slowR + tiny) / (e.fastR + tiny))) : 0.0f;
            const float target = juce::jlimit (-24.0f, 18.0f, 0.9f * am * tr + 0.6f * sm * su);
            e.g = target + gSmooth * (e.g - target);

            const float x = ch[c][i];
            const float y = x * dbToGain (e.g);
            float out = listenDiff ? (y - x) : x + mx * (y - x);
            out *= og;
            if (doClip) out = softClip (out);
            ch[c][i] = dsp::sanitize (out);
            if (std::abs (e.g) > blockMax) { blockMax = std::abs (e.g); blockSigned = e.g; }
        }
    }
    for (auto& e : env)
        for (auto* v : { &e.fastA, &e.slowA, &e.fastR, &e.slowR, &e.g }) *v = dsp::sanitize (*v);
    changeMeter.push (blockMax);
    if (std::abs (blockSigned) >= std::abs (signedChange.load (std::memory_order_relaxed))) signedChange.store (blockSigned, std::memory_order_relaxed);
    outMeter.process (io, n);
}

void CometProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
    f.gr = changeMeter.take();                 // cuanto cambia (dB, sin signo) para la aguja y los LED
    f.extra[0] = signedChange.exchange (0.0f); // con signo: + realza, - atenua
}
} // namespace rs
