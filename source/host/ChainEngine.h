#pragma once
// Grafo de audio de la cadena (INSTRUCCIONES.md §3 reglas de tiempo real, §5 ruteo).
// Los cambios de estructura se preparan en el hilo de mensajes y se publican atomicamente; el hilo de audio
// hace una transicion de 20 ms (10 ms de salida + 10 ms de entrada) reutilizando las instancias de los equipos,
// asi las colas de reverb/delay y los modelos NAM no se pierden. Los grafos viejos se liberan fuera del audio.
#include "ChainModel.h"
#include "Parameters.h"
#include "../core/RackProcessor.h"
#include "../routing/Routing.h"
#include <map>

namespace rs
{
struct PoolParams
{
    std::array<std::array<std::atomic<float>*, SpecRegistry::maxParamsPerRack>, ChainModel::poolSize> p {};
    std::array<std::atomic<float>*, ChainModel::poolSize> bypass {};
    std::array<std::atomic<float>*, SpecRegistry::maxParamsPerRack> prism {}, equinox {};
};

class ChainEngine
{
public:
    explicit ChainEngine (const PoolParams& params);
    ~ChainEngine();
    /** Enlaza Prism/Equinox con sus parametros (llamar cuando PoolParams ya esta completo). */
    void bindRouting();

    /** Con el audio detenido (prepareToPlay): reconstruye todo de forma sincronica. */
    void prepare (double sampleRate, int maxBlock, const ChainModel& model);
    /** Hilo de mensajes: construye un grafo nuevo y lo publica. */
    void rebuild (const ChainModel& model);
    /** Hilo de audio. */
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx);

    void collectGarbage();                       // hilo de mensajes
    bool latencyChanged() const;                 // algun equipo cambio su latencia (Flare al cargar un modelo)
    int totalLatency() const noexcept { return latency.load(); }
    double tailSeconds() const;

    std::shared_ptr<RackProcessor> rack (const juce::String& id) const;
    PrismProcessor& prism() noexcept { return *prismProc; }
    EquinoxProcessor& equinox() noexcept { return *equinoxProc; }
    bool isPrepared() const noexcept { return prepared; }
    void forEachRack (const std::function<void (const juce::String&, RackProcessor&)>& fn);

    /** Ganancias efectivas de los caminos A/B (cables del patchbay). */
    void pathGains (float& ga, float& gb) const;

    struct Graph;

private:
    Graph* buildGraph (const ChainModel& model);
    std::shared_ptr<RackProcessor> getOrCreate (const Slot& s, bool& created);

    const PoolParams& params;
    double fs = 48000;
    int maxBlock = 512;
    bool prepared = false;

    std::map<juce::String, std::shared_ptr<RackProcessor>> racks;   // hilo de mensajes
    std::unique_ptr<PrismProcessor> prismProc;
    std::unique_ptr<EquinoxProcessor> equinoxProc;
    juce::CriticalSection buildLock;

    Graph* current = nullptr;                        // propiedad del hilo de audio
    std::atomic<Graph*> pending { nullptr };
    std::array<std::atomic<Graph*>, 8> retired {};
    std::atomic<Graph*> lastPublished { nullptr };   // para consultas del hilo de mensajes
    std::atomic<int> latency { 0 };

    enum class Fade { none, out, in };
    Fade fade = Fade::none;
    float fadeGain = 1.0f, fadeStep = 0.01f;
    void retire (Graph* g);
};
} // namespace rs
