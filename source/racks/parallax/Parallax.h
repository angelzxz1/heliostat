#pragma once
#include "../../core/RackProcessor.h"
#include <juce_dsp/juce_dsp.h>

namespace rs
{
/** Parallax PX-4 — imagen estereo por bandas (equipo agregado; no esta en INSTRUCCIONES.md).
    Trabaja en medio/lado. El medio no se toca (solo pasa por los mismos all-pass del cruce), asi que
    la suma mono del equipo es siempre la misma, se muevan como se muevan WIDTH y SPACE.
      WIDTH x4   ancho del lado en cada banda (0 = mono, 100 = igual, 200 = doble). Cruces LR4.
      SPACE      ensancha fuentes casi mono: agrega al lado una copia retardada y filtrada del medio;
                 como solo entra en el lado, desaparece al sumar a mono.
      MONO BASS  pasa-altos LR4 sobre el lado: debajo de la frecuencia todo queda en el centro.
      BALANCE    balance de potencia constante; SOLO por banda; SIDE escucha solo el lado.
    Medidor: CORR muestra la correlacion de fase de la salida (-1 … +1). Sin latencia. */
class ParallaxProcessor final : public RackProcessor
{
public:
    enum P { monoBass, balance, widthLo, widthLm, widthHm, widthHi, x1, x2, x3, space, output, meter,
             soloLo, soloLm, soloHm, soloHi, side, power, meterMode };
    static constexpr int numBands = 4;

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    double getTailSeconds() const override { return 0.03; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::parallax; }

    /** Correlacion de la salida en estado estable (para pruebas y medidor). */
    float correlation() const noexcept { return corrOut.load (std::memory_order_relaxed); }

private:
    static constexpr int sub = 32;
    double fs = 48000;
    juce::dsp::LinkwitzRileyFilter<float> split[3], apLow2, apLow3, apMid3;   // canal 0 = medio, 1 = lado
    dsp::Smooth xoSm[3], bassSm;
    dsp::Biquad bassHp[2];                                                    // LR4 = dos Butterworth
    dsp::Biquad spaceHp, spaceLp;
    dsp::DelayLine spaceDl;
    int spaceDelay = 0;
    dsp::Ramp widthR[numBands], bandOn[numBands], spaceR, sideR, glR, grR, outR;
    double eLR = 0, eLL = 0, eRR = 0, corrCoef = 0;
    std::atomic<float> corrOut { 0.0f };
    dsp::LevelMeter inMeter, outMeter;
    void updateCrossovers (const float f[3]);
};
} // namespace rs
