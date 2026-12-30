#pragma once
#include "../../core/RackProcessor.h"
#include <juce_dsp/juce_dsp.h>

namespace rs
{
/** Nimbus NM-2 — reduccion de ruido y de zumbido (equipo agregado; no esta en INSTRUCCIONES.md).
    DE-NOISE: STFT (1024 puntos a 44.1/48 kHz, 2048 a 88.2/96 kHz…, 75 % de solapamiento, ventanas
    raiz de Hann). El piso de ruido de cada banda se estima solo (sigue la media de lo que esta cerca
    del piso; con musica encima solo sube despacio, 3 dB/s); una banda que no supera ese piso por SENS dB se atenua hasta REDUCTION dB (resta
    espectral). SMOOTH suaviza la ganancia en el tiempo y en frecuencia (menos "ruido musical").
    FREEZE congela el piso estimado: se usa despues de que el equipo escucho un tramo de solo ruido.
    Como todo reductor adaptativo, una nota sostenida sin ningun cambio durante varios segundos
    puede empezar a tratarse como ruido: para eso esta FREEZE.
    DE-HUM: HUM dB de atenuacion en 50 Hz (60 HZ: 60 Hz) y sus HARMONICS primeros armonicos.
    LO CUT: pasa-altos de 40 Hz. DELTA: escucha lo que se quita. Latencia fija: un cuadro de STFT. */
class NimbusProcessor final : public RackProcessor
{
public:
    enum P { reduction, sens, smooth, hum, harmonics, output, meter, freeze, hz60, delta, lowcut, power, meterMode };
    static constexpr int maxHarmonics = 8;

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return fftSize; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::nimbus; }

private:
    struct DBiquad   // doble precision: las muescas angostas en 50 Hz necesitan polos muy cerca del circulo
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        double process (double x) noexcept { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
        void reset() noexcept { z1 = z2 = 0; }
    };
    void processFrame();
    void updateHum();

    double fs = 48000;
    int fftOrder = 10, fftSize = 1024, hop = 256, numBins = 513, idx = 0;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, inFifo[2], outFifo[2], work[2];
    std::vector<float> noise, powSm, gainPrev, gainTmp;
    bool noiseInit = false;
    float riseFactor = 1.0f;
    DBiquad humF[2][maxHarmonics];
    int humCount = 0; double humDepth = -1, humBase = 0; int humHarm = -1;
    dsp::Biquad lowCut[2];
    dsp::DelayLine refDelay[2];
    dsp::Ramp outR;
    dsp::LevelMeter inMeter, outMeter;
    dsp::GrMeter grMeter;
    std::atomic<float> lastGr { 0.0f };
};
} // namespace rs
