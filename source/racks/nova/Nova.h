#pragma once
#include "../../core/RackProcessor.h"
#include <juce_dsp/juce_dsp.h>

namespace rs
{
/** Nova NV-1 — clipper (equipo agregado; no esta en INSTRUCCIONES.md). Va antes de Zenith al masterizar.
      INPUT    empuja la señal contra el techo (0 … +18 dB).
      CEILING  nivel maximo de salida (-12 … 0 dBFS).
      SOFT     de corte duro (0 %) a una rodilla suave que empieza hasta 6 dB antes del techo (100 %).
      OVERS    recorte sobremuestreado 4x (menos aliasing). Con OVERS apagado la latencia es la misma,
               asi apagarlo no mueve la compensacion de la DAW.
      LINK     el mismo recorte en los dos canales (la imagen no se mueve).
      MATCH    baja la salida lo mismo que sube INPUT: se compara el recorte a igual nivel.
      DELTA    escucha solo lo que se recorta.
    Medidor: cuanto se recorta (dB) y nivel de salida. */
class NovaProcessor final : public RackProcessor
{
public:
    enum P { input, ceiling, soft, overs, link, match, delta, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return latency; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::nova; }

    /** Curva de recorte para un techo c (lineal) y una suavidad s (0..1). Nunca pasa de c. */
    static float clip (float x, float c, float s) noexcept;

private:
    void processChunk (float* const* ch, int n);
    static void clipBlock (float* const* x, int numCh, int n, float c, float s, bool linked, bool removed, float& peakIn, float& peakOut) noexcept;

    double fs = 48000;
    int maxBlock = 512, latency = 0;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    dsp::DelayLine plainDelay[2];
    dsp::Ramp inRamp, outRamp, ceilRamp;
    dsp::LevelMeter inMeter, outMeter;
    dsp::GrMeter grMeter;
};
} // namespace rs
