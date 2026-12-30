#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Orbit OB-2 — phaser, flanger y tremolo de estudio (equipo agregado; no esta en INSTRUCCIONES.md).
    Aurora AR-1 ya trae versiones simples de estos efectos en 1U; Orbit los amplia:
      MANUAL   centro del barrido: phaser 80 Hz - 5 kHz, flanger 0.1 - 5 ms, tremolo HARMONIC 200 Hz - 2 kHz.
      FEEDBACK con signo (-95 … +95 %): negativo cambia la serie de picos y valles.
      SHAPE    forma del LFO: seno -> triangulo -> cuadrada.
      SPREAD   desfase del LFO entre canales (180 grados en tremolo = auto-pan).
      SYNC     RATE elige division del tempo; con el transporte andando el LFO se ancla al compas.
      8 STAGE  phaser de 8 etapas (si no, 4). HARMONIC tremolo armonico (graves y agudos en contrafase).
      WET      solo señal procesada (para envios). Sin latencia. */
class OrbitProcessor final : public RackProcessor
{
public:
    enum P { rate, depth, feedback, mix, manual, spread, shape, output, meter, type_, sync, stages, harm, wet, power, meterMode };
    enum Type { phaser, flanger, tremolo };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    double getTailSeconds() const override { return 0.3; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::orbit; }

    /** LFO de -1 a +1 para una fase 0..1 y una forma 0 (seno) … 0.5 (triangulo) … 1 (cuadrada). */
    static float lfoShape (double phase, float shape) noexcept;
    /** Divisiones de SYNC: RATE en ocho zonas (2/1, 1/1, 1/2, 1/4, 1/8, 1/8T, 1/16, 1/32). Devuelve negras por ciclo. */
    static double syncBeats (float ratePos) noexcept;

private:
    static constexpr int maxStages = 8;
    double fs = 48000, phase = 0;
    dsp::DelayLine dl[2];
    float ap[2][maxStages] {}, fbState[2] {};
    dsp::OnePole harmSplit[2];
    dsp::Ramp depthR, fbR, manR, mixR, outR, spreadR, shapeR;
    dsp::Ramp typeFade;            // cambio de TYPE sin clic: baja, cambia, sube
    int curType = 0;
    std::atomic<float> lastLfo { 0.0f };
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
