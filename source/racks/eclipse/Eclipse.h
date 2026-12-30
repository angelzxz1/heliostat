#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Eclipse EC-1 — puerta de ruido / expansor / ducker con sidechain. INSTRUCCIONES.md §7.6
    El audio siempre se retrasa 1 ms (latencia fija); con LOOK apagado el detector se retrasa igual. */
class EclipseProcessor final : public RackProcessor
{
public:
    enum P { threshold, range, attack, hold, release, mode, extKey, scHpf, flip, look, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return lookSamples; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::eclipse; }

private:
    double fs = 48000;
    int lookSamples = 48;
    dsp::DelayLine audioDelay[2], detDelay;
    dsp::Biquad hpf[2];
    float env = 0, gainDb = 0;
    bool open = false;
    int holdLeft = 0;
    dsp::LevelMeter inMeter, outMeter;
    dsp::GrMeter grMeter;
};
} // namespace rs
