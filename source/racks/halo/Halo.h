#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Halo HL-1 — ganancia, paneo, ancho, mono de graves, fase. INSTRUCCIONES.md §7.10 */
class HaloProcessor final : public RackProcessor
{
public:
    enum P { gain, pan, width, monoBass, phaseL, phaseR, mono, swap, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::halo; }

private:
    double fs = 48000;
    dsp::Ramp gainR, panL, panR, widthR, monoR, phL, phR, swapR;
    dsp::Biquad sideHp;
    dsp::Smooth bassSm;
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
