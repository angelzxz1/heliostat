#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Horizon HZ-4 — EQ parametrico de 4 bandas + HPF/LPF. INSTRUCCIONES.md §7.3 */
class HorizonProcessor final : public RackProcessor
{
public:
    enum P { hpf, lpf, lowGain, lowFreq, lomidGain, lomidFreq, himidGain, himidFreq, highGain, highFreq, output,
             meter, lowShape, lomidQ, himidQ, highShape, eqIn, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::horizon; }

    /** Respuesta en magnitud (dB) de la cadena con los parametros actuales: para pruebas. */
    double magnitudeDb (double freq) const;

private:
    void updateCoefficients (bool snap);
    static constexpr int sub = 32;
    double fs = 48000;
    enum { fHp, fLp, fLow, fLoMid, fHiMid, fHigh, numF };
    dsp::Biquad filt[numF][2];
    bool enabled[numF] {};
    dsp::Smooth sm[numF * 2];  // frecuencia y ganancia por filtro
    dsp::Ramp outRamp, inRamp;
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
