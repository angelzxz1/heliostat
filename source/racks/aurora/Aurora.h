#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Aurora AR-1 — chorus, phaser, flanger y tremolo. INSTRUCCIONES.md §7.9
    Con SYNC, la perilla RATE elige la division: 1/1, 1/2, 1/4, 1/8, 1/16 (cinco zonas iguales). */
class AuroraProcessor final : public RackProcessor
{
public:
    enum P { rate, depth, feedback, tone, mix, type_, sync, stereo, vintage, wet, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    double getTailSeconds() const override { return 0.05; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::aurora; }

    static double syncedHz (double bpm, float ratePos) noexcept;

private:
    double fs = 48000;
    double phase = 0;
    dsp::DelayLine dl[2];
    float apState[2][6] {}, phFb[2] {}, flFb[2] {};
    dsp::OnePole toneF[2], bbdF[2];
    dsp::Ramp mixRamp, depthRamp;
    juce::Random rng;
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
