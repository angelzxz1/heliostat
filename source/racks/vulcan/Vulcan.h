#pragma once
#include "../../core/RackProcessor.h"
#include <juce_dsp/juce_dsp.h>

namespace rs
{
/** Vulcan VL-1 — pedal de saturacion para guitarra (equipo agregado; no esta en INSTRUCCIONES.md).
    Va antes de Flare. Cuatro circuitos:
      BOOST  realce limpio (hasta +20 dB) que solo se redondea con mucho nivel.
      OD     overdrive: la ganancia actua sobre lo que esta por encima de 720 Hz (joroba de medios
             tipica) y recorta suave.
      DIST   distorsion: mucha ganancia y recorte duro.
      FUZZ   recorte asimetrico muy saturado; BIAS lo lleva al "sputter" de un fuzz con bateria gastada.
    BIAS (todos) desplaza el punto de trabajo: agrega armonicos pares. TONE oscuro -> brillante.
    TIGHT corta graves antes de saturar, MID+ realza 800 Hz, BRIGHT realza agudos, GATE silencia el
    ruido en las pausas. BLEND mezcla con la señal limpia. Recorte sobremuestreado 4x, latencia fija. */
class VulcanProcessor final : public RackProcessor
{
public:
    enum P { drive, tone, level, bias, mix, type_, tight, mid, bright, gate, power, meterMode };
    enum Type { boost, od, dist, fuzz };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return latency; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::vulcan; }

    /** Curva de cada circuito para una entrada ya amplificada y un desplazamiento b (0..1). */
    static float shape (int mode, float x, float b) noexcept;
    /** Ganancia (lineal) de DRIVE para cada circuito. */
    static float driveGain (int mode, float drive01) noexcept;

private:
    void processChunk (float* const* ch, int n);

    double fs = 48000;
    int maxBlock = 512, latency = 0, lastType = -1;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    dsp::Biquad preHp[2], odSplit[2], midPk[2], brightSh[2], toneLp[2], postLp[2];
    dsp::OnePole dcBlock[2];
    dsp::DelayLine dryDelay[2];
    juce::AudioBuffer<float> dryBuf;
    float gateEnv = 0, gateGain = 1;
    dsp::Ramp driveR, levelR, mixR, biasR;
    dsp::Smooth toneSm;
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
