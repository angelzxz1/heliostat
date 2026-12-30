#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Comet CM-1 — modelador de transientes (equipo agregado; no esta en INSTRUCCIONES.md).
    Sin umbral: compara envolventes. ATTACK actua donde una envolvente rapida se adelanta a una lenta
    (el golpe); SUSTAIN donde una envolvente de caida lenta queda por encima de una rapida (la cola).
    Con ATTACK y SUSTAIN en 0 la señal pasa intacta. Sin latencia.
      DIFF  escucha solo lo que el equipo agrega o quita.
      CLIP  limitador suave de salida (los transientes realzados pueden pasar de 0 dBFS).
      LINK  un detector para los dos canales (la imagen no se mueve). */
class CometProcessor final : public RackProcessor
{
public:
    enum P { attack, sustain, mix, output, speed, clip, diff, link, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::comet; }

    static float softClip (float x) noexcept;

private:
    struct Env { float fastA = 0, slowA = 0, fastR = 0, slowR = 0, g = 0; };
    double fs = 48000;
    Env env[2];
    dsp::Ramp atkRamp, susRamp, mixRamp, outRamp;
    dsp::LevelMeter inMeter, outMeter;
    dsp::GrMeter changeMeter;
    std::atomic<float> signedChange { 0.0f };
};
} // namespace rs
