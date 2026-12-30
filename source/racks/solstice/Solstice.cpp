#include "Solstice.h"

namespace rs
{
float SolsticeProcessor::staticGainReduction (float x, float t, float r) noexcept
{
    const float knee = 6.0f, slope = 1.0f - 1.0f / r;
    const float over = x - t;
    if (over <= -knee * 0.5f) return 0.0f;
    if (over >= knee * 0.5f)  return slope * over;
    const float k = over + knee * 0.5f;
    return slope * k * k / (2.0f * knee);
}

void SolsticeProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    for (auto& f : scHpf) f.highpass (fs, 90.0, 0.7071);
    rmsCoef = dsp::coefForMs (10.0, fs);
    peakRel = dsp::coefForMs (10.0, fs);
    makeupRamp.prepare (fs, 20.0); mixRamp.prepare (fs, 20.0);
    makeupRamp.reset (dbToGain (params.value (makeup)));
    mixRamp.reset ((float) params.value (mix) * 0.01f);
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void SolsticeProcessor::reset()
{
    for (auto& f : scHpf) f.reset();
    rmsState = peakEnv = grDb = grSlow = 0;
}

void SolsticeProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext& ctx)
{
    inMeter.process (io, n);
    auto* L = io.getWritePointer (0);
    auto* R = io.getWritePointer (1);

    const bool active = params.on (in);
    const float thr = (float) params.value (threshold);
    const float rat = (float) params.value (ratio);
    const float att = dsp::coefForMs (params.value (attack), fs);
    const float rel = dsp::coefForMs (params.value (release), fs);
    const bool autoR = params.on (autoRel);
    const bool useHpf = params.on (hpf);
    const auto* sc = (params.on (extSc) && ctx.sidechain != nullptr && ctx.sidechain->getNumChannels() > 0) ? ctx.sidechain : nullptr;
    const float relFast = dsp::coefForMs (100.0, fs), relSlow = dsp::coefForMs (1200.0, fs), attSlow = dsp::coefForMs (300.0, fs);
    makeupRamp.set (dbToGain (params.value (makeup)));
    mixRamp.set ((float) params.value (mix) * 0.01f);

    float blockGr = 0;
    for (int i = 0; i < n; ++i)
    {
        float dl, dr;
        if (sc != nullptr) { dl = sc->getSample (0, i); dr = sc->getSample (juce::jmin (1, sc->getNumChannels() - 1), i); }
        else { dl = L[i]; dr = R[i]; }
        if (useHpf) { dl = scHpf[0].process (dl); dr = scHpf[1].process (dr); }

        // detector estereo enlazado: RMS de 10 ms mezclado con pico
        const float pk = juce::jmax (std::abs (dl), std::abs (dr));
        const float sq = 0.5f * (dl * dl + dr * dr);
        rmsState = sq + rmsCoef * (rmsState - sq);
        peakEnv = pk > peakEnv ? pk : pk + peakRel * (peakEnv - pk);
        const float rmsDb = (float) dsp::LevelMeter::gainToDbF (std::sqrt (rmsState) * 1.41421356f); // senoide: RMS*sqrt2 = pico
        const float pkDb  = (float) dsp::LevelMeter::gainToDbF (peakEnv);
        const float levelDb = 0.7f * rmsDb + 0.3f * pkDb;

        const float target = staticGainReduction (levelDb, thr, rat);
        if (autoR)
        {
            // release dependiente del programa: dos etapas (rapida 100 ms + lenta 1.2 s)
            grDb   = target > grDb   ? target + att * (grDb - target)       : target + relFast * (grDb - target);
            grSlow = target > grSlow ? target + attSlow * (grSlow - target) : target + relSlow * (grSlow - target);
            grDb = juce::jmax (grDb, grSlow * 0.6f);
        }
        else
            grDb = target > grDb ? target + att * (grDb - target) : target + rel * (grDb - target);

        const float gr = active ? grDb : 0.0f;
        blockGr = juce::jmax (blockGr, gr);
        const float g = dbToGain (-gr) * (active ? makeupRamp.next() : 1.0f);
        const float m = active ? mixRamp.next() : 1.0f;
        const float wetL = L[i] * g, wetR = R[i] * g;
        L[i] = dsp::sanitize (L[i] + m * (wetL - L[i]));
        R[i] = dsp::sanitize (R[i] + m * (wetR - R[i]));
    }
    rmsState = dsp::sanitize (rmsState);
    grMeter.push (blockGr);
    outMeter.process (io, n);
}

void SolsticeProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
    f.gr = grMeter.take();
}
} // namespace rs
