#include "Eclipse.h"

namespace rs
{
void EclipseProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    lookSamples = juce::jmax (1, (int) std::lround (0.001 * fs));
    for (auto& d : audioDelay) d.prepare (lookSamples + 4);
    detDelay.prepare (lookSamples + 4);
    for (auto& h : hpf) h.highpass (fs, 100.0, 0.7071);
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void EclipseProcessor::reset()
{
    for (auto& d : audioDelay) d.reset();
    detDelay.reset();
    for (auto& h : hpf) h.reset();
    env = 0; gainDb = 0; open = false; holdLeft = 0;
}

void EclipseProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext& ctx)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    const float thr = (float) params.value (threshold), rng = (float) params.value (range);
    const float att = dsp::coefForMs (params.value (attack), fs);
    const float rel = dsp::coefForMs (params.value (release), fs);
    const int holdS = (int) (params.value (hold) * 0.001 * fs);
    const int md = params.index (mode);
    const bool flp = params.on (flip), useHpf = params.on (scHpf), useLook = params.on (look);
    const auto* sc = (params.on (extKey) && ctx.sidechain != nullptr && ctx.sidechain->getNumChannels() > 0) ? ctx.sidechain : nullptr;
    const float envRel = dsp::coefForMs (5.0, fs);
    const float hyst = 3.0f;

    float blockGr = 0;
    for (int i = 0; i < n; ++i)
    {
        float dl, dr;
        if (sc != nullptr) { dl = sc->getSample (0, i); dr = sc->getSample (juce::jmin (1, sc->getNumChannels() - 1), i); }
        else { dl = ch[0][i]; dr = ch[1][i]; }
        if (useHpf) { dl = hpf[0].process (dl); dr = hpf[1].process (dr); }
        float det = juce::jmax (std::abs (dl), std::abs (dr));
        det = detDelay.process (det, useLook ? 0 : lookSamples);   // sin LOOK: el detector va alineado con el audio
        env = det > env ? det : det + envRel * (env - det);
        const float lv = (float) dsp::LevelMeter::gainToDbF (env);

        // logica de puerta con histeresis de 3 dB y HOLD
        float targetDb = 0;
        if (md == 2) // DUCK: atenua cuando el detector supera el umbral
        {
            bool above = open ? lv > thr - hyst : lv > thr;
            if (flp) above = ! above;
            if (above) { open = true; holdLeft = holdS; } else if (holdLeft > 0) --holdLeft; else open = false;
            targetDb = open ? -rng : 0.0f;
        }
        else
        {
            bool above = open ? lv > thr - hyst : lv > thr;
            if (flp) above = ! above;
            if (above) { open = true; holdLeft = holdS; }
            else if (holdLeft > 0) --holdLeft;
            else open = false;
            if (md == 0) targetDb = open ? 0.0f : -rng;                                         // GATE
            else targetDb = open ? 0.0f : juce::jmax (-rng, flp ? -(lv - thr) : (lv - thr));    // EXP 1:2
        }
        gainDb = targetDb > gainDb ? targetDb + att * (gainDb - targetDb) : targetDb + rel * (gainDb - targetDb);
        const float g = dbToGain (gainDb);
        for (int c = 0; c < 2; ++c)
            ch[c][i] = dsp::sanitize (audioDelay[c].process (ch[c][i], lookSamples) * g);
        blockGr = juce::jmax (blockGr, -gainDb);
    }
    for (auto& h : hpf) h.sanitizeState();
    grMeter.push (blockGr);
    outMeter.process (io, n);
}

void EclipseProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
    f.gr = grMeter.take();
}
} // namespace rs
