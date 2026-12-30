#pragma once
// Interfaz comun de un equipo (INSTRUCCIONES.md §3). Cada equipo es un modulo autocontenido:
// lee sus parametros como posiciones 0..1 desde un bloque de atomicos (el pool de ranuras del host
// o, en el futuro, el APVTS de su plugin suelto) y los convierte con su ParamSpec.
#include "Spec.h"
#include "Dsp.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>

namespace rs
{
/** Datos de reproduccion y buses auxiliares para un bloque. */
struct ProcessContext
{
    const juce::AudioBuffer<float>* sidechain = nullptr;  // bus de sidechain estereo (o nullptr)
    double bpm = 120.0;
    bool isPlaying = false;
    double ppqPosition = 0.0;
};

/** Valores para los medidores (lectura desde el hilo de mensajes). */
struct MeterFrame
{
    float inPeak[2] { -120, -120 }, inRms[2] { -120, -120 };
    float outPeak[2] { -120, -120 }, outRms[2] { -120, -120 };
    float gr = 0;                       // reduccion de ganancia (dB positivos)
    std::array<float, 16> extra {};     // valores propios del equipo (Lumen, Meridian, Zenith, GR por banda...)
    bool active = true;                 // false si POWER/BYPASS: medidores a reposo

    // espectro para las pantallas tactiles (Nebula, Pulsar): dB por banda logaritmica 20 Hz - 20 kHz
    static constexpr int spectrumBins = 96;
    std::array<float, spectrumBins> specPost {}, specPre {};
    int specMask = 0;                   // 1 = specPost valido, 2 = specPre valido
};

/** Bloque de parametros de una instancia: posiciones 0..1 en el orden de su RackSpec. */
struct ParamBlock
{
    std::array<std::atomic<float>*, SpecRegistry::maxParamsPerRack> ptr {};
    const RackSpec* spec = nullptr;

    float pos (int i) const noexcept { return ptr[(size_t) i] != nullptr ? ptr[(size_t) i]->load (std::memory_order_relaxed) : spec->params[(size_t) i].def; }
    double value (int i) const noexcept { return spec->params[(size_t) i].toValue (pos (i)); }
    bool on (int i) const noexcept { return pos (i) >= 0.5f; }
    int index (int i) const noexcept { return spec->params[(size_t) i].indexAt (pos (i)); }
    bool off (int i) const noexcept { return spec->params[(size_t) i].isOffAt (pos (i)); }
};

class RackProcessor
{
public:
    virtual ~RackProcessor() = default;

    void bindParams (const ParamBlock& p) { params = p; }
    const ParamBlock& getParams() const noexcept { return params; }

    virtual void prepare (double sampleRate, int maxBlock, int numChannels) = 0; // estereo siempre
    virtual void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) = 0; // in-place, sin asignar, sin locks
    virtual void reset() = 0;
    virtual int getLatencySamples() const = 0;
    virtual double getTailSeconds() const { return 0.0; }
    virtual void getMeters (MeterFrame&) = 0;   // lock-free
    virtual RackType type() const = 0;

    /** Analisis pesado fuera del hilo de audio (afinador). Lo llama el temporizador de medidores. */
    virtual void updateAnalysis() {}
    /** El host avisa que el equipo dejo de procesarse (bypass / power): medidores a reposo. */
    virtual void setActive (bool) {}

    /** Indice del parametro POWER en el spec. */
    int powerIndex() const noexcept { return params.spec != nullptr ? params.spec->indexOf ("power") : -1; }

protected:
    ParamBlock params;

    // Ayudas para medidores comunes
    static void fillLevels (dsp::LevelMeter& in, dsp::LevelMeter& out, MeterFrame& f)
    {
        for (int c = 0; c < 2; ++c)
        {
            f.inPeak[c] = in.takePeakDb (c);   f.inRms[c] = in.rmsDb (c);
            f.outPeak[c] = out.takePeakDb (c); f.outRms[c] = out.rmsDb (c);
        }
    }
};

std::unique_ptr<RackProcessor> createRack (RackType t);
} // namespace rs
