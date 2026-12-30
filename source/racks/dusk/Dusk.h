#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Dusk DS-1 — de-esser. INSTRUCCIONES.md §7.12
    Latencia fija de 2 ms (lookahead); con LOOK apagado el detector se retrasa igual que el audio. */
class DuskProcessor final : public RackProcessor
{
public:
    enum P { freq, threshold, range, mix, band, listen, link, look, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return lookSamples; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::dusk; }

private:
    double fs = 48000;
    int lookSamples = 96;
    dsp::Biquad detHp[2], splitHp[2];
    dsp::DelayLine audioDelay[2], detDelay[2];
    dsp::Smooth freqSm;
    float env[2] { 0, 0 }, grDb[2] { 0, 0 };
    dsp::Ramp mixRamp;
    dsp::LevelMeter inMeter, outMeter;
    dsp::GrMeter grMeter;
};
} // namespace rs
