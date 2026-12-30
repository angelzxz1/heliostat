#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Corona CR-2 — reverb algoritmica (FDN 8x8 con matriz de Householder). INSTRUCCIONES.md §7.4 */
class CoronaProcessor final : public RackProcessor
{
public:
    enum P { predelay, decay, size, mix, loCut, hiCut, damp, width, meter, type_, mod, freeze, monoLo, wet, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    double getTailSeconds() const override;
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::corona; }

private:
    static constexpr int N = 8, sub = 32;
    double fs = 48000;
    dsp::DelayLine pre, lines[N], diff[4], er;
    float lineLen[N] {}, lfoPhase[N] {}, lfoInc[N] {};
    dsp::OnePole dampF[N];
    dsp::Biquad loCutF[2], hiCutF[2];
    dsp::OnePole monoLoF;
    float fb[N] {};
    dsp::Smooth sizeSm, preSm;
    dsp::Ramp mixRamp, inRamp, widthRamp;
    int lastType = -1;
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
