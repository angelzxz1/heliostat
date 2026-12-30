#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Gemini GM-2 — doblador (equipo agregado; no esta en INSTRUCCIONES.md).
    Cada voz es una copia del medio (L+R)/2 desafinada unos cents con un desplazador de tono por linea
    de retardo (dos lecturas que se cruzan con ventanas sin², ventana de 40 ms) y retrasada.
      DETUNE  0 … 30 cents. La voz izquierda sube y la derecha baja.
      DELAY   0 … 40 ms de retardo de las voces (cada voz con un desfase propio).
      WIDTH   apertura de las voces en el estereo. MIX mezcla seco / voces.
      4 VOICE dos voces mas, con la mitad de desafinacion y mas retardo.
      HPF     las voces no llevan graves (debajo de 120 Hz). HUMAN deriva lenta de afinacion y tiempo.
      WET     solo las voces (para envios). Sin latencia. */
class GeminiProcessor final : public RackProcessor
{
public:
    enum P { detune, delay, width, mix, voices4, hpf, human, wet, power, meterMode };
    static constexpr int maxVoices = 4;

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    double getTailSeconds() const override { return 0.1; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::gemini; }

private:
    double fs = 48000;
    float window = 1920;                       // 40 ms
    dsp::DelayLine line;
    double ph[maxVoices] {};
    double humanPhase = 0;
    dsp::Biquad hp;
    dsp::Ramp centsR, delayR, widthR, mixR, extraR, hpfR;
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
