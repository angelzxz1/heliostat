#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Umbra UM-1 — octavador analogico para guitarra o bajo (equipo agregado; no esta en INSTRUCCIONES.md).
    Monofonico, como los pedales clasicos: toca una nota a la vez.
      Un filtro de seguimiento (RANGE: BASS / GTR / HIGH) aisla la fundamental; un comparador con
      histeresis cuenta sus ciclos y dos divisores (flip-flops) dan la mitad y la cuarta parte de la
      frecuencia. OCT -1 y OCT -2 son la fundamental multiplicada por esos divisores (conservan el
      timbre y la dinamica); con SQUARE son ondas cuadradas con la envolvente de la nota (mas sinte).
      OCT +1 es la rectificacion de onda completa. TONE filtra las octavas graves.
      GATE silencia las octavas por debajo de -50 dBFS (sin "ruido" del divisor en las pausas).
    Las octavas salen al centro. Sin latencia. */
class UmbraProcessor final : public RackProcessor
{
public:
    enum P { dry, sub1, sub2, up, tone, range, gate, square, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::umbra; }

private:
    double fs = 48000;
    int lastRange = -1;
    dsp::Biquad trackHp, trackLp1, trackLp2, upHp, upLp, toneLp1, toneLp2;
    dsp::OnePole upDc;
    float env = 0, gateG = 0;
    bool high = false;
    float ff1 = 1.0f, ff2 = 1.0f;
    dsp::Ramp dryR, s1R, s2R, upR;
    dsp::Smooth toneSm;
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
