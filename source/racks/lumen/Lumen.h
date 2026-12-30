#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Lumen LM-1 — medidor de sonoridad ITU-R BS.1770-4 / EBU R128 (no procesa audio). INSTRUCCIONES.md §7.11 */
class LumenProcessor final : public RackProcessor
{
public:
    enum P { target, run, reset_, truePk, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::lumen; }

    void clearIntegration() noexcept;
    float momentary() const noexcept  { return mLufs.load(); }
    float shortTerm() const noexcept  { return sLufs.load(); }
    float integrated() const noexcept { return iLufs.load(); }
    float range() const noexcept      { return lra.load(); }
    float truePeakMax() const noexcept { return tpMax.load(); }

private:
    static constexpr int bins = 751;   // -70 .. +5 LUFS en pasos de 0.1
    double fs = 48000;
    dsp::Biquad shelf[2], hp[2];
    dsp::TruePeak tp[2];
    int subLen = 4800, subCount = 0;
    double subEnergy = 0;
    double ring[30] {}; int ringPos = 0, ringFill = 0;
    std::array<double, bins> iEnergy {}, sEnergy {};
    std::array<int, bins> iCount {}, sCount {};
    double sxy = 0, sxx = 0, syy = 0; float corrCoef = 0;
    float peakHold = 0;
    bool lastReset = false;
    std::atomic<float> mLufs { -120 }, sLufs { -120 }, iLufs { -120 }, lra { 0 }, tpMax { -120 }, corr { 0 };
    dsp::LevelMeter inMeter;
    void computeIntegrated();
};
} // namespace rs
