#pragma once
#include "../../core/RackProcessor.h"
#include "../../core/Svf.h"
#include "../../core/Analyzer.h"
#include <juce_dsp/juce_dsp.h>

namespace rs
{
/** Nebula NB-6 — dinamica multibanda (3U, pantalla tactil).
    4 bandas separadas por cruces Linkwitz-Riley de 24 dB/oct con compensacion de fase (la suma de
    las bandas sin procesar es plana) + 2 bandas dinamicas flotantes (campana con ganancia dinamica,
    detector pasabanda en su frecuencia) aplicadas en serie despues de la suma.
    Cada banda: THRESH, RANGE (negativo comprime hacia abajo, positivo expande hacia arriba, limita
    el cambio maximo), ATTACK, RELEASE, GAIN, SOLO, ON. Globales: RATIO, KNEE, AUTO REL, OUTPUT, MIX.
    El orden de los parametros coincide con shared/racks.json (lo comprueba una prueba). */
class NebulaProcessor final : public RackProcessor
{
public:
    static constexpr int numBands = 4, numDyn = 2;
    // bandas: base 3 + b*7
    enum BandField { bThresh, bRange, bAttack, bRelease, bGain, bSolo, bOn, bandFields };
    // dinamicas: base 31 + d*9
    enum DynField { dOn, dFreq, dQ, dThresh, dRange, dAttack, dRelease, dGain, dSolo, dynFields };
    enum Global { xover1 = 0, xover2 = 1, xover3 = 2, ratio = 49, knee, autoRel, output, mix, power };
    static constexpr int bandParam (int b, BandField f) noexcept { return 3 + b * bandFields + f; }
    static constexpr int dynParam (int d, DynField f) noexcept { return 3 + numBands * bandFields + d * dynFields + f; }

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::nebula; }

private:
    struct Dynamics
    {
        float env = 0;        // detector de pico (lineal)
        float cur = 0;        // cambio de ganancia aplicado (dB, con signo)
        float sustain = 0;    // promedio lento de |cur| para AUTO REL
        float process (float level, float thr, float range, float kneeDb, float slope,
                       float att, float rel, float detRel, float sustainCoef, bool autoRel) noexcept;
        void reset() noexcept { env = cur = sustain = 0; }
    };

    double fs = 48000;
    juce::dsp::LinkwitzRileyFilter<float> split[3], apLow2, apLow3, apMid3, dryAp[3];
    dsp::Smooth xoSm[3];
    Dynamics bandDyn[numBands], dynDyn[numDyn];
    dsp::SvfState dynFilter[numDyn][2], dynDetect[numDyn][2];
    dsp::SvfCoefs dynFilterC[numDyn], dynDetectC[numDyn];
    dsp::Smooth dynFreqSm[numDyn], dynQSm[numDyn];
    dsp::Ramp outRamp, mixRamp;
    dsp::LevelMeter inMeter, outMeter;
    dsp::GrMeter grMeter;
    std::atomic<float> bandDelta[numBands + numDyn] {};
    dsp::SpectrumAnalyzer preSpec, postSpec;
    void updateCrossovers (const float f[3]);
};
} // namespace rs
