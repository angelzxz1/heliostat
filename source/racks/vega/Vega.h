#pragma once
#include "../../core/RackProcessor.h"
#include "../../core/PitchTracker.h"
#include <juce_dsp/juce_dsp.h>

namespace rs
{
/** Vega VG-2 — armonizador, cambiador de voz y drop de guitarra (equipo agregado; no esta en INSTRUCCIONES.md).
    Dos voces transportadas (PITCH; VOICE 2 con LEVEL 2), FINE en cents y GLIDE (barridos tipo whammy).
    MODE elige el motor:
      VOICE  vocoder de fase con bloqueo por picos (Laroche y Dolson 1999) y envolvente espectral "true
             envelope" (Röbel y Rodet 2005) cuya resolucion sigue a la nota detectada. FORMANT mueve la
             envelope sin cambiar la nota; KEEP FORMANT la conserva al transportar (voz natural; apagado,
             "ardilla" / "gigante"). Latencia: la ventana, 21 ms (HQ: 43 ms, mejor en voces graves).
      DROP   motor en el tiempo para guitarra y bajo: re-muestrea la señal (todas las notas de un acorde
             se mueven exacto) y empalma por correlacion cuando el retardo se sale de su ventana de 20 ms.
             Latencia 12 ms. FORMANT, KEEP FORMANT y HQ no se usan.
      ROBOT  como VOICE con las fases a cero: voz monotona de robot (PITCH cambia el timbre).
    WIDE: L y R desafinados +/-8 cents (voz doblada). Con PITCH, FINE y FORMANT en 0 la voz 1 es la entrada
    exacta, solo retrasada. */
class VegaProcessor final : public RackProcessor
{
public:
    enum P { pitch, formant, mix, output, fine, voice2, level2, glide, meter, mode, keep, hq, wide, power, meterMode };
    enum Mode { voiceMode, dropMode, robotMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return latency; }
    double getTailSeconds() const override { return 2.0 * fftSize / fs; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::vega; }

private:
    static constexpr int numVoices = 2;
    void configure (bool highQuality, int newMode);
    void updateTargets();
    void processFrame();
    void analyse (int c);
    void spectralEnvelope();
    void synthVoice (int c, int v, double ratio, double fRatio, bool envNeeded, float gain);
    double ratioVC[numVoices][2] {};
    float dropSample (int v, int c, double ratio) noexcept;
    double bestSplice (double d, bool down) const noexcept;

    double fs = 48000;
    int curMode = voiceMode, latency = 1024;
    bool curHq = false, isWide = false;
    // --- VOICE / ROBOT (vocoder de fase)
    int baseOrder = 10, fftOrder = 10, fftSize = 1024, hop = 256, numBins = 513, idx = 0, maxSize = 2048;
    std::unique_ptr<juce::dsp::FFT> fftLo, fftHi;
    juce::dsp::FFT* fft = nullptr;
    std::vector<float> window, inFifo[2], outFifo[2], work, sum, yv, cep, mag, phs, freqInst, envLog, envLin;
    std::vector<float> prevPhase[2], synPhase[2][numVoices];
    std::vector<int> peaks, bounds;
    float maxMag = 0;
    dsp::PitchTracker tracker;
    // --- DROP (dominio del tiempo)
    struct Tap { double d = 0, dOld = 0; int xfPos = 0, xfLen = 1; bool xf = false; };
    Tap taps[numVoices][2];
    dsp::DelayLine dl[2], monoDl;
    int dLo = 100, dRange = 960, dHi = 1060, segLen = 288;
    // --- comun
    dsp::DelayLine dryDelay[2];
    double semis[numVoices] {}, formSemis = 0;
    bool semisInit = false;
    float lvl2 = 0;
    dsp::Ramp mixR, outR, lvl2R;
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
