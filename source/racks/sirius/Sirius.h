#pragma once
#include "../../core/RackProcessor.h"
#include "../../core/Svf.h"

namespace rs
{
/** Sirius SR-1 — excitador armonico y realce de graves (equipo agregado; no esta en INSTRUCCIONES.md).
    Agudos: la señal pasa por un pasaaltos (TUNE, 24 dB/oct), un generador de armonicos y se SUMA a la
    original (no es un EQ: agrega brillo que no estaba). TYPE elige los armonicos: EVEN (pares, calido,
    "valvula"), ODD (impares, mas filoso) o MIX. DRIVE es cuanto se satura el generador; como el generador
    trabaja sobre la señal normalizada por su envolvente, el color no depende del nivel de entrada.
    AMOUNT es cuanto se suma.
    BASS: realce psicoacustico de graves. Aisla la fundamental (por debajo de 100 Hz, o 60 Hz con LOW),
    genera sus armonicos 2.o a 5.o (se oyen en parlantes chicos, telefonos y auriculares) y suma un poco
    de la fundamental. AIR: estante +3 dB en 12 kHz. LISTEN: solo lo agregado.
    Los armonicos se generan sobre una señal limitada a 0.2 fs para que el aliasing quede por encima
    de 0.4 fs (19 kHz a 48 kHz) sin sobremuestreo. Sin latencia. */
class SiriusProcessor final : public RackProcessor
{
public:
    enum P { tune, drive, amount, bass, output, mode, listen, low, air, power, meterMode };
    enum Type { even, both, odd };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::sirius; }

    /** Generador de armonicos sobre u (señal normalizada, |u| <= ~1) con saturacion d. */
    static float shape (float u, float d, int type) noexcept;

private:
    double fs = 48000, lastTune = -1;
    bool lastLow = false;
    struct Chan
    {
        dsp::Biquad hp1, hp2, aa1, aa2, post, postLp;   // agudos
        dsp::Biquad bLp1, bLp2, bHp, bLp;               // graves
        dsp::SvfState airS;
        float env = 0, envB = 0;
        void reset() { for (auto* b : { &hp1, &hp2, &aa1, &aa2, &post, &postLp, &bLp1, &bLp2, &bHp, &bLp }) b->reset(); airS.reset(); env = envB = 0; }
    } ch[2];
    dsp::SvfCoefs airC;
    dsp::Ramp amtR, bassR, outR, airR;
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
