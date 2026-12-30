#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Twilight TW-1 — delay de cinta con wow/flutter, saturacion y sincronia. INSTRUCCIONES.md §7.5
    Con SYNC activo la perilla TIME se ignora (propuesta principal del documento). */
class TwilightProcessor final : public RackProcessor
{
public:
    enum P { time, feedback, wow, tone, mix, div, sync, ppong, tape, wet, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    double getTailSeconds() const override;
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::twilight; }

    static double syncedMs (double bpm, int divIndex) noexcept;

private:
    double fs = 48000;
    dsp::DelayLine line[2];
    dsp::OnePole toneF[2], tapeF[2];
    dsp::Biquad dcBlock[2];
    float timeSm = 0, timeCoef = 0;
    float wowPh = 0, flutPh = 0, drift = 0, driftTarget = 0;
    int driftCount = 0;
    juce::Random rng;
    dsp::Ramp fbRamp, mixRamp;
    float lastTimeMs = 330;
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
