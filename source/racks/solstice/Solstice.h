#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Solstice SL-2 — compresor de bus estereo (VCA, "glue"). INSTRUCCIONES.md §7.1 */
class SolsticeProcessor final : public RackProcessor
{
public:
    enum P { threshold, ratio, attack, release, makeup, mix, meter, in, extSc, hpf, autoRel, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::solstice; }

    /** Curva estatica (dB de entrada -> dB de reduccion), rodilla suave de 6 dB. Publica para pruebas. */
    static float staticGainReduction (float levelDb, float thresholdDb, float ratio) noexcept;

private:
    double fs = 48000;
    dsp::Biquad scHpf[2];
    float rmsState = 0, peakEnv = 0;
    float grDb = 0, grSlow = 0;
    float rmsCoef = 0, peakRel = 0;
    dsp::Ramp makeupRamp, mixRamp;
    dsp::LevelMeter inMeter, outMeter;
    dsp::GrMeter grMeter;
};
} // namespace rs
