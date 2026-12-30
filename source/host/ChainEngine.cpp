#include "ChainEngine.h"

namespace rs
{
//==============================================================================
/** Un equipo dentro del grafo: maneja BYPASS (del host) y POWER (del equipo) con un fundido de 5 ms,
    y en bypass deja pasar la senal retrasada su latencia para no desalinear. */
struct SlotRunner
{
    std::shared_ptr<RackProcessor> rack;
    std::atomic<float>* bypassParam = nullptr;
    std::atomic<float>* powerParam = nullptr;
    dsp::DelayLine dry[2];
    int latency = 0;
    float mixOff = 0.0f, step = 0.01f;   // 0 = procesado, 1 = en bypass
    bool wasActive = true;

    void prepare (double fs)
    {
        latency = rack->getLatencySamples();
        for (auto& d : dry) d.prepare (latency + 8);
        step = 1.0f / (float) juce::jmax (1.0, 0.005 * fs);
        mixOff = isOff() ? 1.0f : 0.0f;
        wasActive = mixOff < 1.0f;
    }
    bool isOff() const noexcept
    {
        return (bypassParam != nullptr && bypassParam->load (std::memory_order_relaxed) >= 0.5f)
            || (powerParam != nullptr && powerParam->load (std::memory_order_relaxed) < 0.5f);
    }
    void process (juce::AudioBuffer<float>& io, juce::AudioBuffer<float>& scratch, int n, const ProcessContext& ctx)
    {
        const float target = isOff() ? 1.0f : 0.0f;
        // la senal seca retrasada siempre se mantiene al dia
        if (target == 1.0f && mixOff >= 1.0f)
        {
            for (int c = 0; c < 2; ++c)
            {
                auto* x = io.getWritePointer (c);
                for (int i = 0; i < n; ++i) x[i] = dry[c].process (x[i], latency);
            }
            if (wasActive) { rack->setActive (false); wasActive = false; }
            return;
        }
        if (! wasActive) { rack->setActive (true); wasActive = true; }
        const bool transition = mixOff != target;
        if (transition)
            for (int c = 0; c < 2; ++c) scratch.copyFrom (c, 0, io, c, 0, n);
        else
            for (int c = 0; c < 2; ++c) { auto* x = io.getReadPointer (c); for (int i = 0; i < n; ++i) dry[c].push (x[i]); }

        rack->process (io, n, ctx);

        if (transition)
        {
            for (int i = 0; i < n; ++i)
            {
                mixOff = target > mixOff ? juce::jmin (target, mixOff + step) : juce::jmax (target, mixOff - step);
                for (int c = 0; c < 2; ++c)
                {
                    const float d = dry[c].process (scratch.getSample (c, i), latency);
                    auto* y = io.getWritePointer (c);
                    y[i] = y[i] + mixOff * (d - y[i]);
                }
            }
        }
    }
};

struct ChainEngine::Graph
{
    std::vector<std::unique_ptr<SlotRunner>> segs[4];
    bool split = false;
    int latPre = 0, latA = 0, latB = 0, latPost = 0;
    int comp = 0;                // retardo de compensacion
    bool compOnA = false;        // si el camino A es el mas corto
    dsp::DelayLine compDelay[2];
    juce::AudioBuffer<float> bufA, bufB, scratch;
    int total() const noexcept { return latPre + (split ? juce::jmax (latA, latB) : latA) + latPost; }
};

//==============================================================================
ChainEngine::ChainEngine (const PoolParams& p) : params (p)
{
    prismProc = std::make_unique<PrismProcessor>();
    equinoxProc = std::make_unique<EquinoxProcessor>();
}

void ChainEngine::bindRouting()
{
    ParamBlock pb; pb.spec = &SpecRegistry::get().prism();   pb.ptr = params.prism;   prismProc->bindParams (pb);
    ParamBlock eb; eb.spec = &SpecRegistry::get().equinox(); eb.ptr = params.equinox; equinoxProc->bindParams (eb);
}

ChainEngine::~ChainEngine()
{
    delete current;
    delete pending.exchange (nullptr);
    for (auto& r : retired) delete r.exchange (nullptr);
}

std::shared_ptr<RackProcessor> ChainEngine::getOrCreate (const Slot& s, bool& created)
{
    created = false;
    auto it = racks.find (s.id);
    if (it != racks.end() && it->second->type() == s.type) return it->second;
    std::shared_ptr<RackProcessor> r (createRack (s.type).release());
    if (r == nullptr) return nullptr;
    ParamBlock pb;
    pb.spec = &SpecRegistry::get().rack (s.type);
    for (size_t i = 0; i < pb.ptr.size(); ++i) pb.ptr[i] = i < pb.spec->params.size() ? params.p[(size_t) s.pool][i] : nullptr;
    r->bindParams (pb);
    racks[s.id] = r;
    created = true;
    return r;
}

ChainEngine::Graph* ChainEngine::buildGraph (const ChainModel& model)
{
    auto* g = new Graph();
    g->split = model.split;
    g->bufA.setSize (2, maxBlock); g->bufB.setSize (2, maxBlock); g->scratch.setSize (2, maxBlock);

    // equipos que ya no estan en la cadena: se sueltan (viven mientras un grafo viejo los use)
    for (auto it = racks.begin(); it != racks.end();)
        it = model.find (it->first) == nullptr ? racks.erase (it) : std::next (it);

    for (int s = 0; s < 4; ++s)
    {
        for (auto& slot : model.segs[(size_t) s])
        {
            bool created = false;
            auto r = getOrCreate (slot, created);
            if (r == nullptr) continue;
            if (created) r->prepare (fs, maxBlock, 2);
            auto run = std::make_unique<SlotRunner>();
            run->rack = r;
            run->bypassParam = params.bypass[(size_t) slot.pool];
            const int pi = r->powerIndex();
            run->powerParam = pi >= 0 ? params.p[(size_t) slot.pool][(size_t) pi] : nullptr;
            run->prepare (fs);
            g->segs[s].push_back (std::move (run));
        }
    }
    auto sumLat = [] (const std::vector<std::unique_ptr<SlotRunner>>& v) { int l = 0; for (auto& r : v) l += r->latency; return l; };
    g->latPre = sumLat (g->segs[0]); g->latA = sumLat (g->segs[1]); g->latB = sumLat (g->segs[2]); g->latPost = sumLat (g->segs[3]);
    g->comp = std::abs (g->latA - g->latB);
    g->compOnA = g->latA < g->latB;
    for (auto& d : g->compDelay) d.prepare (g->comp + 8);
    return g;
}

void ChainEngine::prepare (double sampleRate, int block, const ChainModel& model)
{
    const juce::ScopedLock sl (buildLock);
    fs = sampleRate; maxBlock = juce::jmax (32, block);
    for (auto& [id, r] : racks) r->prepare (fs, maxBlock, 2);
    prismProc->prepare (fs, maxBlock, 2);
    equinoxProc->prepare (fs, maxBlock, 2);
    fadeStep = 1.0f / (float) juce::jmax (1.0, 0.010 * fs);
    prepared = true;

    // con el audio detenido se puede reemplazar directamente
    retire (current);
    delete pending.exchange (nullptr);
    current = buildGraph (model);
    lastPublished = current;
    latency = current->total();
    fade = Fade::none; fadeGain = 1.0f;
}

void ChainEngine::rebuild (const ChainModel& model)
{
    if (! prepared) return;
    const juce::ScopedLock sl (buildLock);
    auto* g = buildGraph (model);
    lastPublished = g;
    latency = g->total();
    delete pending.exchange (g);   // un pendiente que el audio no llego a tomar se descarta aqui
}

void ChainEngine::retire (Graph* g)
{
    if (g == nullptr) return;
    for (auto& r : retired)
    {
        Graph* expected = nullptr;
        if (r.compare_exchange_strong (expected, g)) return;
    }
    // sin hueco (no deberia pasar con el temporizador activo): se pierde antes que liberar en el audio
}

void ChainEngine::collectGarbage()
{
    for (auto& r : retired) delete r.exchange (nullptr);
}

bool ChainEngine::latencyChanged() const
{
    auto* g = lastPublished.load();
    if (g == nullptr) return false;
    for (auto& seg : g->segs)
        for (auto& r : seg)
            if (r->rack->getLatencySamples() != r->latency) return true;
    return false;
}

double ChainEngine::tailSeconds() const
{
    double t = 0;
    for (auto& [id, r] : racks) t = juce::jmax (t, r->getTailSeconds());
    return t;
}

std::shared_ptr<RackProcessor> ChainEngine::rack (const juce::String& id) const
{
    auto it = racks.find (id);
    return it != racks.end() ? it->second : nullptr;
}

void ChainEngine::forEachRack (const std::function<void (const juce::String&, RackProcessor&)>& fn)
{
    for (auto& [id, r] : racks) fn (id, *r);
}

void ChainEngine::pathGains (float& ga, float& gb) const
{
    EquinoxProcessor::pathGains (equinoxProc->getParams(), ga, gb);
}

//==============================================================================
void ChainEngine::process (juce::AudioBuffer<float>& io, int n, const ProcessContext& ctx)
{
    // transicion de estructura: salida -> cambio -> entrada
    if (fade == Fade::none && pending.load (std::memory_order_acquire) != nullptr)
        fade = current != nullptr ? Fade::out : Fade::in;
    if (fade == Fade::in && fadeGain <= 0.0f)
        if (auto* g = pending.exchange (nullptr)) { retire (current); current = g; }
    if (current == nullptr && fade == Fade::in && pending.load() != nullptr)
    {
        current = pending.exchange (nullptr);
    }

    if (current != nullptr)
    {
        auto& g = *current;
        auto runSeg = [&] (int s, juce::AudioBuffer<float>& buf) { for (auto& r : g.segs[s]) r->process (buf, g.scratch, n, ctx); };
        runSeg (0, io);
        if (g.split)
        {
            if (prismProc->getParams().on (PrismProcessor::power))
                prismProc->split (io, g.bufA, g.bufB, n);
            else
                for (int c = 0; c < 2; ++c) { g.bufA.copyFrom (c, 0, io, c, 0, n); g.bufB.copyFrom (c, 0, io, c, 0, n); }
            runSeg (1, g.bufA);
            runSeg (2, g.bufB);
            if (g.comp > 0)
            {   // compensacion de latencia entre caminos (antes del ALIGN del Equinox)
                auto& b = g.compOnA ? g.bufA : g.bufB;
                for (int c = 0; c < 2; ++c) { auto* x = b.getWritePointer (c); for (int i = 0; i < n; ++i) x[i] = g.compDelay[c].process (x[i], g.comp); }
            }
            const auto mode = prismProc->getParams().on (PrismProcessor::power) ? prismProc->currentMode() : SplitMode::full;
            if (equinoxProc->getParams().on (EquinoxProcessor::power))
                equinoxProc->mix (g.bufA, g.bufB, io, n, mode);
            else
            {   // Equinox apagado: suma 1:1 sin ajustes (decodificando L/R o M/S)
                for (int i = 0; i < n; ++i)
                {
                    const float al = g.bufA.getSample (0, i), ar = g.bufA.getSample (1, i), bl = g.bufB.getSample (0, i), br = g.bufB.getSample (1, i);
                    float yl, yr;
                    if (mode == SplitMode::lr)      { yl = 0.5f * (al + ar); yr = 0.5f * (bl + br); }
                    else if (mode == SplitMode::ms) { const float m = 0.5f * (al + ar), s = 0.5f * (bl + br); yl = m + s; yr = m - s; }
                    else                            { yl = al + bl; yr = ar + br; }
                    io.setSample (0, i, yl); io.setSample (1, i, yr);
                }
            }
        }
        else
            runSeg (1, io);
        runSeg (3, io);
    }

    // rampa de la transicion
    if (fade != Fade::none)
    {
        for (int i = 0; i < n; ++i)
        {
            if (fade == Fade::out) fadeGain = juce::jmax (0.0f, fadeGain - fadeStep);
            else                   fadeGain = juce::jmin (1.0f, fadeGain + fadeStep);
            for (int c = 0; c < io.getNumChannels(); ++c) io.getWritePointer (c)[i] *= fadeGain;
        }
        if (fade == Fade::out && fadeGain <= 0.0f) fade = Fade::in;          // el cambio ocurre al inicio del proximo bloque
        else if (fade == Fade::in && fadeGain >= 1.0f && pending.load() == nullptr) fade = Fade::none;
        else if (fade == Fade::in && fadeGain >= 1.0f) fade = Fade::out;     // llego otro cambio mientras entraba
    }
}
} // namespace rs
