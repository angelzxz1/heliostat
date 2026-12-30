#pragma once
#include "../../core/RackProcessor.h"
#include "../../core/Svf.h"

namespace rs
{
/** Quasar QR-2 — filtro de envolvente, auto-wah y pedal wah (equipo agregado; no esta en INSTRUCCIONES.md).
    Un filtro de estado variable resonante (pasabanda "wah"; con LOW PASS, pasabajos tipo envelope filter)
    que se mueve segun MODE:
      ENV    la envolvente de la entrada: FREQ es donde arranca y RANGE cuantas octavas sube (o baja, si es
             negativo) con la nota mas fuerte. SENS es la ganancia del detector (dB: mas, abre antes) y SPEED
             lo rapido que sigue el ataque y suelta la nota.
      AUTO   un LFO (RATE, o division del tempo con SYNC) barre RANGE octavas desde FREQ.
      PEDAL  pedal wah: FREQ es la posicion del pedal (talon -> punta); para automatizarlo o mapearlo a un
             pedal de expresion por MIDI desde el DAW.
    RESO es la resonancia (Q 0.7 … 16). STEREO: en AUTO el canal R va 90 grados corrido; en ENV cada canal
    sigue su propia envolvente. METER FREQ muestra donde esta el filtro. Sin latencia. */
class QuasarProcessor final : public RackProcessor
{
public:
    enum P { freq, range, reso, mix, sens, speed, rate, output, meter, mode, sync, lp, stereo, power, meterMode };
    enum Mode { env, autoWah, pedal };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    double getTailSeconds() const override { return 0.1; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::quasar; }

    /** Frecuencia actual del filtro (canal L), para medidores y pruebas. */
    float currentHz() const noexcept { return lastHz.load (std::memory_order_relaxed); }

private:
    static constexpr int ctlStep = 8;   // los coeficientes se recalculan cada 8 muestras
    double fs = 48000, phase = 0;
    dsp::SvfState svf[2];
    dsp::SvfCoefs co[2];
    float envF[2] {}, logF[2] {};
    bool fInit = false;
    int ctl = 0;
    dsp::Ramp mixR, outR;
    std::atomic<float> lastHz { 400.0f };
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
