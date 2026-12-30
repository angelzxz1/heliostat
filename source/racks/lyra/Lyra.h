#pragma once
#include "../../core/RackProcessor.h"
#include "../../core/PitchTracker.h"
#include <vector>

namespace rs
{
/** Lyra LY-3 — correccion de afinacion en tiempo real (equipo agregado; no esta en INSTRUCCIONES.md).
    Para voces y otras fuentes monofonicas (una nota a la vez).

    DETECCION: YIN sobre la suma mono diezmada a ~12 kHz (ventana de 21 ms, cada 4 ms) y luego un
    refinamiento a la frecuencia de muestreo completa: la frecuencia queda a menos de 1 cent.
    RANGE ajusta las frecuencias buscadas: LOW 55-500 Hz, MID 75-900 Hz, HIGH 140-1400 Hz.

    NOTA DESTINO: la mas cercana de las notas habilitadas (12 interruptores, uno por nota; la pantalla
    los pone por tonalidad y escala), con un poco de histeresis para no saltar entre dos notas.
      RETUNE    tiempo con que la correccion llega a la nota (0 = efecto "robot").
      HUMANIZE  en notas sostenidas el RETUNE se alarga (hasta 5x): el vibrato natural sobrevive.
      FLEX      si la nota ya esta a menos de FLEX cents de la correcta, no se toca.
      AMOUNT    cuanto de la correccion se aplica. TRANSPOSE suma semitonos enteros. A4 REF afina la escala.

    DESPLAZAMIENTO: la señal se lee de una linea de retardo a otra velocidad; cuando la lectura se
    aleja demasiado salta exactamente un periodo de la nota detectada, con un fundido corto. Como el
    salto es de un periodo, la forma de onda empalma sin costura. Los formantes se mueven con la
    correccion (imperceptible en correcciones de afinacion; en TRANSPOSE grandes suena "ardilla").
    Latencia fija de ~14 ms (lo que pide la nota mas grave del rango LOW). */
class LyraProcessor final : public RackProcessor
{
public:
    enum P { nC, nCs, nD, nDs, nE, nF, nFs, nG, nGs, nA, nAs, nB,
             speed, humanize, flex, amount, transpose, ref, mix, output, range, power };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return latency; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::lyra; }

    /** Ultima frecuencia detectada (Hz, 0 = sin nota). Para pruebas y pantalla. */
    float detectedHz() const noexcept { return inHz.load (std::memory_order_relaxed); }
    /** Nota destino (MIDI) para una nota detectada 'midi' con las notas habilitadas 'mask' (bit 0 = C). */
    static int nearestAllowed (double midi, int mask, int previous) noexcept;

private:
    void detect();

    double fs = 48000;
    int latency = 0;
    // deteccion
    dsp::PitchTracker tracker;
    float period = 0;          // periodo detectado (muestras a fs), 0 = sin nota
    int target = -1;           // nota MIDI destino
    double heldSec = 0;
    float corr = 0, corrFrom = 0, corrTo = 0; int corrStep = 0, corrLen = 1;
    // desplazador
    dsp::DelayLine line[2], dryLine[2];
    double dA = 0, dB = 0; int xfPos = 0, xfLen = 0; bool xf = false;
    dsp::Ramp mixR, outR;
    // medidores
    std::atomic<float> inHz { 0.0f }, outHz { 0.0f }, targetNote { -1.0f }, corrCents { 0.0f };
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
