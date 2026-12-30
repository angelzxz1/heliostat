#pragma once
#include "../../core/RackProcessor.h"
#include <juce_dsp/juce_dsp.h>

namespace rs
{
/** Ember EM-2 — cinta y saturacion (equipo agregado; no esta en INSTRUCCIONES.md).
    Tres caracteres:
      TAPE  saturacion suave simetrica + transporte de cinta: pre/de-enfasis (los agudos saturan antes),
            golpe de cabeza (BUMP), caida de agudos (HF), WOW/FLUTTER y siseo opcional (HISS).
      TUBE  saturacion asimetrica (armonicos pares), ganancia unitaria a bajo nivel.
      IRON  transformador: los graves saturan antes que el resto.
    La no linealidad corre sobremuestreada 4x. La latencia es fija (sobremuestreo + centro del wow)
    en los tres modos, asi el cambio de modo no mueve la compensacion de la DAW. */
class EmberProcessor final : public RackProcessor
{
public:
    enum P { drive, tone, output, mix, bump, hf, wow, flutter, meter, type_, autoGain, emph, hiss, power, meterMode };
    enum Type { tape, tube, iron };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return latency; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::ember; }

    /** Curva de cada modo (publica para las pruebas). */
    static float shape (int mode, float x) noexcept;

private:
    void processChunk (float* const* ch, int n);

    double fs = 48000;
    int maxBlock = 512, latency = 0, osLatency = 0, wowCenter = 0;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    dsp::Biquad preEmph[2], deEmph[2], bumpF[2], hfLp[2], tiltLo[2], tiltHi[2];
    dsp::OnePole dcBlock[2], ironSplit[2], hissHp[2];
    dsp::DelayLine wowLine[2], dryDelay[2];
    dsp::Ramp driveRamp, outRamp, mixRamp;
    dsp::Smooth toneSm, bumpSm, hfSm;
    double wowPhase = 0, flutterPhase = 0, driftPhase = 0;
    int lastType = -1;
    juce::Random rng;
    juce::AudioBuffer<float> dryBuf;   // seco alineado con la latencia del camino saturado
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
