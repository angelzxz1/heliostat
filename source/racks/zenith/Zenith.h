#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Zenith ZL-1 — limitador brickwall con techo, true peak y dither. INSTRUCCIONES.md §7.2
    Latencia fija (lookahead 1.5 ms + retardo del detector de true peak) para que no cambie al mover TRUE PK. */
class ZenithProcessor final : public RackProcessor
{
public:
    enum P { input, ceiling, release, truePk, link, autoRel, dither, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return latency; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::zenith; }

private:
    double fs = 48000;
    int look = 72, latency = 78;
    dsp::TruePeak tp[2];
    dsp::DelayLine audioDelay[2], peakDelay[2];
    // min-hold (gain) por ventana deslizante + filtro de caja
    std::vector<float> holdBuf[2], boxBuf[2];
    int holdPos = 0, boxPos = 0;
    double boxSum[2] { 0, 0 };
    float relState[2] { 1, 1 };
    float grAvg = 0;
    dsp::Ramp inRamp, ceilRamp;
    juce::Random rng;
    dsp::LevelMeter inMeter, outMeter;
    dsp::GrMeter grMeter;
    float outPeakHold = 0;
    std::atomic<float> outLevel { -120.0f };
};
} // namespace rs
