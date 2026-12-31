#include "PluginProcessor.h"
#if ! RS_HEADLESS_TESTS
 #include "PluginEditor.h"
#endif
#include "Presets.h"
#include "Language.h"
#include "../racks/flare/Flare.h"
#include <set>

namespace rs
{
namespace
{
juce::String poolPrefix (int pool) { return "slot" + juce::String (pool + 1).paddedLeft ('0', 2); }
const char* const prismModes[] = { "full", "band", "lr", "ms" };

/** Valor real de un parametro para el JSON (unidades reales, §11.1). */
juce::var encodeValue (const ParamSpec& s, float pos, bool isPrismMode)
{
    switch (s.kind)
    {
        case ParamKind::toggle: return pos >= 0.5f;
        case ParamKind::sel:
        {
            const int i = s.indexAt (pos);
            if (isPrismMode) return juce::String (prismModes[juce::jlimit (0, 3, i)]);
            const auto o = s.options[i];
            if (o.containsOnly ("-0123456789.")) return o.getDoubleValue();
            return o;
        }
        case ParamKind::knob:
        default:
        {
            if (s.isOffAt (pos)) return s.ends == Ends::negInf ? juce::String ("-inf") : juce::String ("OFF");
            const double v = s.toValue (pos);
            return std::round (v * 10000.0) / 10000.0;
        }
    }
}

float decodeValue (const ParamSpec& s, const juce::var& v, bool isPrismMode)
{
    switch (s.kind)
    {
        case ParamKind::toggle: return (bool) v ? 1.0f : 0.0f;
        case ParamKind::sel:
        {
            if (isPrismMode)
                for (int i = 0; i < 4; ++i) if (v.toString().equalsIgnoreCase (prismModes[i])) return s.positionForIndex (i);
            for (int i = 0; i < s.options.size(); ++i)
                if (s.options[i].equalsIgnoreCase (v.toString()) || (v.isDouble() || v.isInt()) && std::abs (s.options[i].getDoubleValue() - (double) v) < 1e-6 && s.options[i].containsOnly ("-0123456789."))
                    return s.positionForIndex (i);
            return s.def;
        }
        case ParamKind::knob:
        default:
            if (v.isString())
            {
                const auto t = v.toString();
                if (t.equalsIgnoreCase ("off")) return s.ends == Ends::offHigh ? 1.0f : 0.0f;
                if (t.equalsIgnoreCase ("-inf")) return 0.0f;
                return s.toPosition (t.getDoubleValue());
            }
            return s.toPosition ((double) v);
    }
}

using FileCache = std::map<juce::String, juce::MemoryBlock>;

/** Huella del contenido (FNV-1a de 64 bits + tamano) para la cache de archivos del historial. */
juce::String contentKey (const juce::MemoryBlock& m)
{
    juce::uint64 h = 1469598103934665603ull;
    auto* p = static_cast<const juce::uint8*> (m.getData());
    for (size_t i = 0; i < m.getSize(); ++i) { h ^= p[i]; h *= 1099511628211ull; }
    return juce::String::toHexString ((juce::int64) h) + "-" + juce::String ((juce::int64) m.getSize());
}

juce::var fileToVar (const FileRef& f, bool withData, FileCache* cache = nullptr)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("label", f.label);
    o->setProperty ("file", f.fileName);
    o->setProperty ("detail", f.detail);
    if (withData)
    {
        o->setProperty ("path", f.path);
        if (! f.data.isEmpty())
        {
            if (cache != nullptr)
            {   // historial: solo una clave; el contenido queda una vez en la cache
                const auto key = contentKey (f.data);
                if (cache->find (key) == cache->end()) (*cache)[key] = f.data;
                o->setProperty ("cacheKey", key);
            }
            else o->setProperty ("data", f.data.toBase64Encoding());
        }
    }
    return o;
}

FileRef varToFile (const juce::var& v, const FileCache* cache = nullptr)
{
    FileRef f;
    if (! v.isObject()) return f;
    f.label = v["label"].toString();
    f.fileName = v["file"].toString();
    f.detail = v["detail"].toString();
    f.path = v["path"].toString();
    if (v.hasProperty ("data")) f.data.fromBase64Encoding (v["data"].toString());
    if (f.data.isEmpty() && cache != nullptr && v.hasProperty ("cacheKey"))
        if (auto it = cache->find (v["cacheKey"].toString()); it != cache->end()) f.data = it->second;
    if (f.data.isEmpty() && f.path.isNotEmpty() && juce::File::isAbsolutePath (f.path))
        juce::File (f.path).loadFileAsData (f.data);
    return f;
}
} // namespace

//==============================================================================
juce::AudioProcessor::BusesProperties RackSuiteProcessor::makeBuses (RackType unit)
{
    auto b = BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
    // los plugins sueltos solo ofrecen sidechain si el equipo lo usa
    if (unit == RackType::none || unit == RackType::solstice || unit == RackType::eclipse)
        b = b.withInput ("Sidechain", juce::AudioChannelSet::stereo(), false);
    return b;
}

const juce::String RackSuiteProcessor::getName() const
{
    return isUnit() ? juce::String (RS_PRODUCT_NAME) + " " + unitSpec()->name : juce::String (RS_PRODUCT_NAME);
}

RackSuiteProcessor::RackSuiteProcessor (RackType unit)
    : AudioProcessor (makeBuses (unit)), unitType (unit), engine (rawParams)
{
    const auto& reg = SpecRegistry::get();
    // la DAW ve todos los parametros en Heliostat; en un plugin suelto, solo los de su equipo
    auto publish = [this] (PositionParameter* prm, bool visible)
    {
        if (visible) { addParameter (prm); allParams.push_back (prm); }
        else hiddenParams.emplace_back (prm);
    };
    if (isUnit()) uiScale = 0.7f;
    for (int p = 0; p < ChainModel::poolSize; ++p)
    {
        for (int i = 0; i < SpecRegistry::maxParamsPerRack; ++i)
        {
            const bool own = isUnit() && p == 0 && i < (int) unitSpec()->params.size();
            auto* prm = own ? new PositionParameter (unitSpec()->params[(size_t) i].id, *unitSpec(), i, 0)
                            : new PositionParameter (poolPrefix (p) + ".p" + juce::String (i + 1).paddedLeft ('0', 2), p, i, PositionParameter::Kind::slotParam, &poolInfo);
            publish (prm, own || ! isUnit());
            poolParams[(size_t) p][(size_t) i] = prm;
            rawParams.p[(size_t) p][(size_t) i] = prm->raw();
        }
        const bool own = isUnit() && p == 0;
        auto* b = new PositionParameter (own ? juce::String ("bypass") : poolPrefix (p) + ".bypass", p, 0, PositionParameter::Kind::slotBypass, own ? nullptr : &poolInfo);
        publish (b, own || ! isUnit());
        bypassParams[(size_t) p] = b;
        rawParams.bypass[(size_t) p] = b->raw();
    }
    for (int i = 0; i < (int) reg.prism().params.size(); ++i)
    {
        auto* prm = new PositionParameter ("prism." + reg.prism().params[(size_t) i].id, reg.prism(), i);
        publish (prm, ! isUnit()); prismParams[(size_t) i] = prm; rawParams.prism[(size_t) i] = prm->raw();
    }
    for (int i = 0; i < (int) reg.equinox().params.size(); ++i)
    {
        auto* prm = new PositionParameter ("equinox." + reg.equinox().params[(size_t) i].id, reg.equinox(), i);
        publish (prm, ! isUnit()); equinoxParams[(size_t) i] = prm; rawParams.equinox[(size_t) i] = prm->raw();
    }
    engine.bindRouting();
    lastSent.assign (allParams.size(), -1.0f);

    // estado inicial: el preset del diseno, o el equipo con sus valores por defecto
    loadJson (isUnit() ? juce::String ("{}") : PresetManager::factoryJson (PresetManager::factoryNames()[0]));
    resetHistory();
    startTimerHz (30);
}

RackSuiteProcessor::~RackSuiteProcessor() { stopTimer(); }

const char* const RackSuiteProcessor::inModeNames[RackSuiteProcessor::numInModes] = { "STEREO", "MONO", "LEFT", "RIGHT" };
const char* const RackSuiteProcessor::outModeNames[RackSuiteProcessor::numOutModes] = { "STEREO", "MONO" };

bool RackSuiteProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // mono o estereo en cada lado: mono->mono, mono->estereo, estereo->estereo y estereo->mono
    const auto out = layouts.getMainOutputChannelSet();
    const auto in = layouts.getMainInputChannelSet();
    const auto monoOrStereo = [] (const juce::AudioChannelSet& c) { return c == juce::AudioChannelSet::stereo() || c == juce::AudioChannelSet::mono(); };
    if (! monoOrStereo (out) || ! monoOrStereo (in)) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::stereo() && sc != juce::AudioChannelSet::mono()) return false;
    }
    return true;
}

void RackSuiteProcessor::prepareToPlay (double sr, int block)
{
    const juce::ScopedLock sl (stateLock);
    sampleRate = sr; blockSize = block;
    scBuffer.setSize (2, block);
    workBuffer.setSize (2, block);
    engine.prepare (sr, block, model);
    for (int s = 0; s < 4; ++s)
        for (auto& slot : model.segs[(size_t) s])
            if (slot.type == RackType::flare) loadFlareFiles (slot);
    setLatencySamples (engine.totalLatency());
    tail = engine.tailSeconds();
}

void RackSuiteProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const auto t0 = juce::Time::getHighResolutionTicks();
    const int n = buffer.getNumSamples();
    if (n == 0) return;

    auto mainIn = getBusBuffer (buffer, true, 0);
    auto mainOut = getBusBuffer (buffer, false, 0);
    if (n > workBuffer.getNumSamples()) { workBuffer.setSize (2, n, false, false, true); scBuffer.setSize (2, n, false, false, true); }

    // la cadena es siempre estereo: una entrada mono se duplica
    if (mainIn.getNumChannels() == 0) workBuffer.clear (0, n);
    else
        for (int c = 0; c < 2; ++c)
        {
            workBuffer.copyFrom (c, 0, mainIn, juce::jmin (c, mainIn.getNumChannels() - 1), 0, n);
            auto* x = workBuffer.getWritePointer (c);
            for (int i = 0; i < n; ++i) x[i] = dsp::sanitize (x[i]);   // la DAW puede entregar NaN/Inf
        }
    // selector de entrada: MONO = (L+R)/2 a los dos lados; LEFT/RIGHT = un solo canal a los dos lados
    // (una guitarra en la entrada 1 de la interfaz suena en ambos lados de la cadena)
    {
        auto* l = workBuffer.getWritePointer (0);
        auto* r = workBuffer.getWritePointer (1);
        switch (inMode.load (std::memory_order_relaxed))
        {
            case inMono:  for (int i = 0; i < n; ++i) l[i] = r[i] = 0.5f * (l[i] + r[i]); break;
            case inLeft:  workBuffer.copyFrom (1, 0, workBuffer, 0, 0, n); break;
            case inRight: workBuffer.copyFrom (0, 0, workBuffer, 1, 0, n); break;
            default: break;
        }
    }

    ProcessContext ctx;
    if (getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() > 0)
        {
            for (int c = 0; c < 2; ++c) scBuffer.copyFrom (c, 0, sc, juce::jmin (c, sc.getNumChannels() - 1), 0, n);
            ctx.sidechain = &scBuffer;
        }
    }
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) ctx.bpm = *bpm;
            ctx.isPlaying = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition()) ctx.ppqPosition = *ppq;
        }

    juce::AudioBuffer<float> io (workBuffer.getArrayOfWritePointers(), 2, n);
    engine.process (io, n, ctx);

    // salida: MONO (o un bus de salida mono) = (L+R)/2; un centro mono conserva su nivel
    if (outMode.load (std::memory_order_relaxed) == outMono || mainOut.getNumChannels() == 1)
    {
        auto* l = workBuffer.getWritePointer (0);
        auto* r = workBuffer.getWritePointer (1);
        for (int i = 0; i < n; ++i) l[i] = r[i] = 0.5f * (l[i] + r[i]);
    }
    for (int c = 0; c < mainOut.getNumChannels(); ++c)
        mainOut.copyFrom (c, 0, workBuffer, juce::jmin (c, 1), 0, n);

    // carga de DSP: tiempo de proceso / duracion del bloque, promedio de 1 s
    const double secs = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
    cpuAccum += secs; cpuTime += n / sampleRate;
    if (cpuTime >= 1.0) { cpuLoad = (float) (cpuAccum / cpuTime); cpuAccum = cpuTime = 0; }
}

//==============================================================================
void RackSuiteProcessor::timerCallback()
{
    engine.collectGarbage();
    engine.forEachRack ([] (const juce::String&, RackProcessor& r) { r.updateAnalysis(); });
    if (engine.isPrepared() && engine.latencyChanged())
    {
        const juce::ScopedLock sl (stateLock);
        engine.rebuild (model);
        setLatencySamples (engine.totalLatency());
    }
    tail = engine.tailSeconds();

    if (ioLayoutChanged.exchange (false) && onStructureChanged) onStructureChanged();

    // una edicion desde la UI entra al historial cuando termina el gesto y pasan 350 ms sin cambios
    // (3 s como maximo si un gesto quedo abierto)
    if (uiEditPending)
    {
        const auto quiet = juce::Time::getMillisecondCounter() - lastUiEdit;
        if ((activeGestures == 0 && quiet > 350) || quiet > 3000)
        {
            uiEditPending = false;
            activeGestures = 0;
            const bool couldUndo = ! undoStack.isEmpty();
            commitHistory();
            if (! couldUndo && ! undoStack.isEmpty() && onStructureChanged) onStructureChanged();
        }
    }
}

//==============================================================================
void RackSuiteProcessor::commitHistory()
{
    if (restoring) return;
    const auto s = snapshot();
    if (s == historyCurrent) return;
    if (historyCurrent.isNotEmpty())
    {
        undoStack.add (historyCurrent);
        while (undoStack.size() > maxHistory) undoStack.remove (0);
    }
    historyCurrent = s;
    redoStack.clear();
}

void RackSuiteProcessor::resetHistory()
{
    undoStack.clear(); redoStack.clear();
    uiEditPending = false; activeGestures = 0;
    fileCache.clear();
    historyCurrent = snapshot();
}

void RackSuiteProcessor::markUiEdit()
{
    uiEditPending = true;
    lastUiEdit = juce::Time::getMillisecondCounter();
}

juce::var RackSuiteProcessor::historyOp (const juce::String& op)
{
    if (uiEditPending) { uiEditPending = false; activeGestures = 0; commitHistory(); }
    auto& from = op == "redo" ? redoStack : undoStack;
    auto& to   = op == "redo" ? undoStack : redoStack;
    if (! from.isEmpty())
    {
        to.add (historyCurrent);
        historyCurrent = from[from.size() - 1];
        from.remove (from.size() - 1);
        restoring = true;
        loadJson (historyCurrent, true);
        restoring = false;
        dirty = true;
        if (onStructureChanged) onStructureChanged();
    }
    return describeState();
}

void RackSuiteProcessor::resetPoolToDefaults (int pool, RackType t)
{
    const auto& spec = SpecRegistry::get().rack (t);
    for (int i = 0; i < SpecRegistry::maxParamsPerRack; ++i)
        poolParams[(size_t) pool][(size_t) i]->setValueNotifyingHost (i < (int) spec.params.size() ? spec.params[(size_t) i].def : 0.0f);
    bypassParams[(size_t) pool]->setValueNotifyingHost (0.0f);
}

void RackSuiteProcessor::structureChanged (bool markDirty)
{
    for (auto& t : poolInfo.type) t = (int) RackType::none;
    for (auto& s : model.segs)
        for (auto& slot : s) poolInfo.type[(size_t) slot.pool] = (int) slot.type;
    engine.rebuild (model);
    setLatencySamples (engine.totalLatency());
    if (! isUnit())   // en un plugin suelto los nombres de los parametros no cambian nunca
        updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withParameterInfoChanged (true));
    if (markDirty) dirty = true;
    if (onStructureChanged) onStructureChanged();
}

void RackSuiteProcessor::loadFlareFiles (const Slot& s, bool loadAmp, bool loadIr)
{
    auto r = engine.rack (s.id);
    auto* flare = dynamic_cast<FlareProcessor*> (r.get());
    if (flare == nullptr) return;
    const juce::String id = s.id;
    std::weak_ptr<int> alive = aliveToken;
    if (loadAmp && ! s.amp.data.isEmpty())
        flare->loadModel (s.amp.data.toString(), [this, id, alive] (bool ok, juce::String detail)
        {
            if (alive.expired()) return;
            if (auto* sl = model.find (id)) { sl->amp.detail = ok ? detail : juce::String ("ERROR: ") + detail; if (! ok) sl->amp.data.reset(); }
            if (onStructureChanged) onStructureChanged();
        });
    if (loadIr && ! s.ir.data.isEmpty())
        flare->loadIR (s.ir.data, [this, id, alive] (bool ok, juce::String detail)
        {
            if (alive.expired()) return;
            if (auto* sl = model.find (id)) sl->ir.detail = ok ? detail : juce::String ("ERROR: ") + detail;
        });
}

//==============================================================================
PositionParameter* RackSuiteProcessor::paramFor (const juce::var& target, int index) const
{
    if (target.isString())
    {
        const auto t = target.toString();
        if (t == "prism"   && index >= 0 && index < (int) SpecRegistry::get().prism().params.size())   return prismParams[(size_t) index];
        if (t == "equinox" && index >= 0 && index < (int) SpecRegistry::get().equinox().params.size()) return equinoxParams[(size_t) index];
        if (t == "bypass"  && index >= 0 && index < ChainModel::poolSize) return bypassParams[(size_t) index];
        return nullptr;
    }
    const int pool = (int) target;
    if (pool >= 0 && pool < ChainModel::poolSize && index >= 0 && index < SpecRegistry::maxParamsPerRack)
        return poolParams[(size_t) pool][(size_t) index];
    return nullptr;
}

void RackSuiteProcessor::setParamFromUi (const juce::var& target, int index, float value)
{
    if (auto* p = paramFor (target, index))
    {
        p->setFromUi (value);
        dirty = true;
        markUiEdit();
        if (! target.isString())
            for (auto& sg : model.segs)
                for (auto& slot : sg)
                    if (slot.pool == (int) target && slot.rackPreset.isNotEmpty() && ! slot.rackPresetDirty)
                    {
                        slot.rackPresetDirty = true;
                        if (onStructureChanged) onStructureChanged();
                    }
    }
}

void RackSuiteProcessor::gestureFromUi (const juce::var& target, int index, bool begin)
{
    if (auto* p = paramFor (target, index))
    {
        if (begin) { p->beginChangeGesture(); ++activeGestures; }
        else { p->endChangeGesture(); activeGestures = juce::jmax (0, activeGestures - 1); markUiEdit(); }
    }
}

juce::var RackSuiteProcessor::allParamValues() const
{
    auto* o = new juce::DynamicObject();
    for (int p = 0; p < ChainModel::poolSize; ++p)
    {
        juce::Array<juce::var> vals;
        for (auto* prm : poolParams[(size_t) p]) vals.add (prm->getValue());
        o->setProperty ("p" + juce::String (p), vals);
        o->setProperty ("b" + juce::String (p), bypassParams[(size_t) p]->getValue());
    }
    juce::Array<juce::var> xo, mx;
    for (auto* prm : prismParams) if (prm != nullptr) xo.add (prm->getValue());
    for (auto* prm : equinoxParams) if (prm != nullptr) mx.add (prm->getValue());
    o->setProperty ("prism", xo);
    o->setProperty ("equinox", mx);
    return o;
}

juce::var RackSuiteProcessor::collectParamChanges()
{
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    bool any = false;
    for (size_t i = 0; i < allParams.size(); ++i)
    {
        const float v = allParams[i]->getValue();
        if (v == lastSent[i]) continue;
        lastSent[i] = v;
        auto* p = allParams[i];
        juce::String key;
        if (p->kind == PositionParameter::Kind::slotParam || (p->kind == PositionParameter::Kind::fixed && p->pool >= 0)) key = juce::String (p->pool) + ":" + juce::String (p->index);
        else if (p->kind == PositionParameter::Kind::slotBypass) key = "b:" + juce::String (p->pool);
        else key = (p->paramID.startsWith ("prism") ? "prism:" : "equinox:") + juce::String (p->index);
        o->setProperty (key, v);
        any = true;
    }
    return any ? juce::var (o.get()) : juce::var();
}

juce::var RackSuiteProcessor::describeState() const
{
    auto* o = new juce::DynamicObject();
    if (isUnit()) o->setProperty ("unit", rackKey (unitType));
    o->setProperty ("split", model.split);
    {
        auto* io = new juce::DynamicObject();
        io->setProperty ("in", inModeNames[inMode.load()]);
        io->setProperty ("out", outModeNames[outMode.load()]);
        io->setProperty ("busIn", getMainBusNumInputChannels());     // canales que da la DAW
        io->setProperty ("busOut", getMainBusNumOutputChannels());
        o->setProperty ("io", io);
    }
    o->setProperty ("count", model.countInChain());
    o->setProperty ("total", model.totalRacks());
    o->setProperty ("atLimit", model.atLimit());
    o->setProperty ("maxPerPath", ChainModel::maxPerPath);
    auto* segs = new juce::DynamicObject();
    for (Seg s : { Seg::pre, Seg::a, Seg::b, Seg::post })
    {
        juce::Array<juce::var> arr;
        for (auto& slot : model.seg (s))
        {
            auto* so = new juce::DynamicObject();
            so->setProperty ("id", slot.id);
            so->setProperty ("type", rackKey (slot.type));
            so->setProperty ("pool", slot.pool);
            so->setProperty ("preset", slot.rackPreset);
            so->setProperty ("presetDirty", slot.rackPresetDirty);
            if (slot.type == RackType::flare)
            {
                so->setProperty ("amp", fileToVar (slot.amp, false));
                so->setProperty ("ir", fileToVar (slot.ir, false));
            }
            arr.add (so);
        }
        segs->setProperty (segName (s), arr);
    }
    o->setProperty ("segs", segs);
    if (model.sel.has_value())
    {
        auto* sel = new juce::DynamicObject();
        sel->setProperty ("seg", segName (model.sel->seg));
        sel->setProperty ("i", model.sel->index);
        o->setProperty ("sel", sel);
    }
    auto* pr = new juce::DynamicObject();
    pr->setProperty ("name", presetName);
    pr->setProperty ("dirty", dirty);
    o->setProperty ("preset", pr);
    o->setProperty ("scale", uiScale);
    o->setProperty ("vuRef", vuRef);
    o->setProperty ("latency", engine.totalLatency());
    o->setProperty ("canUndo", ! undoStack.isEmpty() || uiEditPending);
    o->setProperty ("canRedo", ! redoStack.isEmpty());
    return o;
}

juce::var RackSuiteProcessor::collectMeters (bool)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("cpu", juce::roundToInt (cpuLoad.load() * 100.0f));
    float ga = 0, gb = 0; engine.pathGains (ga, gb);
    o->setProperty ("ga", ga); o->setProperty ("gb", gb);

    MeterFrame f;
    juce::String target;
    bool ok = false;
    if (model.sel.has_value() && model.sel->seg == Seg::split) { engine.prism().getMeters (f); target = "prism"; ok = true; f.active = engine.prism().getParams().on (PrismProcessor::power); }
    else if (model.sel.has_value() && model.sel->seg == Seg::mix) { engine.equinox().getMeters (f); target = "equinox"; ok = true; f.active = engine.equinox().getParams().on (EquinoxProcessor::power); }
    else if (auto* s = model.selectedSlot())
        if (auto r = engine.rack (s->id))
        {
            r->getMeters (f);
            target = s->id; ok = true;
            const int pi = r->powerIndex();
            f.active = bypassParams[(size_t) s->pool]->getValue() < 0.5f && (pi < 0 || poolParams[(size_t) s->pool][(size_t) pi]->getValue() >= 0.5f);
        }
    if (ok)
    {
        auto arr = [] (const float* v, int k) { juce::Array<juce::var> a; for (int i = 0; i < k; ++i) a.add (v[i]); return a; };
        auto* m = new juce::DynamicObject();
        m->setProperty ("target", target);
        m->setProperty ("active", f.active);
        m->setProperty ("inPeak", arr (f.inPeak, 2)); m->setProperty ("inRms", arr (f.inRms, 2));
        m->setProperty ("outPeak", arr (f.outPeak, 2)); m->setProperty ("outRms", arr (f.outRms, 2));
        m->setProperty ("gr", f.gr);
        m->setProperty ("extra", arr (f.extra.data(), (int) f.extra.size()));
        if (f.specMask & 1) m->setProperty ("spec", arr (f.specPost.data(), MeterFrame::spectrumBins));
        if (f.specMask & 2) m->setProperty ("specPre", arr (f.specPre.data(), MeterFrame::spectrumBins));
        m->setProperty ("fs", sampleRate);
        o->setProperty ("m", m);
    }
    return o;
}

//==============================================================================
juce::var RackSuiteProcessor::chainOp (const juce::String& op, const juce::Array<juce::var>& args)
{
    const juce::ScopedLock sl (stateLock);
    auto arg = [&] (int i) { return i < args.size() ? args[i] : juce::var(); };
    bool structural = true, markDirty = true;

    // un plugin suelto no tiene cadena que editar
    if (isUnit() && op != "bypass" && op != "reset" && op != "state") return describeState();

    if (op == "insert")
    {
        const auto t = rackTypeFromKey (arg (0).toString());
        if (t == RackType::none || (int) t >= numRackTypes) return describeState();
        const Slot* s = nullptr;
        if (auto sg = segFromName (arg (1).toString())) s = model.insertAt (t, *sg, (int) arg (2));
        else s = model.insertFromLibrary (t);
        if (s != nullptr) resetPoolToDefaults (s->pool, t);
        else structural = false;
    }
    else if (op == "remove")
        structural = model.remove (arg (0).toString());
    else if (op == "move")
    {
        if (auto sg = segFromName (arg (1).toString())) structural = model.move (arg (0).toString(), *sg, (int) arg (2));
    }
    else if (op == "duplicate")
    {
        const auto* src = model.find (arg (0).toString());
        const int srcPool = src != nullptr ? src->pool : -1;
        if (auto* d = model.duplicate (arg (0).toString()))
        {
            for (int i = 0; i < SpecRegistry::maxParamsPerRack; ++i)
                poolParams[(size_t) d->pool][(size_t) i]->setValueNotifyingHost (poolParams[(size_t) srcPool][(size_t) i]->getValue());
            bypassParams[(size_t) d->pool]->setValueNotifyingHost (bypassParams[(size_t) srcPool]->getValue());
        }
        else structural = false;
    }
    else if (op == "split")
        model.setSplit ((bool) arg (0));
    else if (op == "io")
    {
        // ("in" | "out", indice o nombre del modo)
        const bool isIn = arg (0).toString() == "in";
        const int n = isIn ? numInModes : numOutModes;
        int m = -1;
        for (int i = 0; i < n; ++i) if (arg (1).toString().equalsIgnoreCase (isIn ? inModeNames[i] : outModeNames[i])) m = i;
        if (m < 0 && (arg (1).isInt() || arg (1).isDouble())) m = (int) arg (1);
        if (m >= 0 && m < n) { (isIn ? inMode : outMode) = m; dirty = true; }
        structural = false;
    }
    else if (op == "select")
    {
        if (auto sg = segFromName (arg (0).toString())) model.select (Selection { *sg, (int) arg (1) });
        structural = false; markDirty = false;
    }
    else if (op == "bypass")
    {
        if (auto* s = model.find (arg (0).toString()))
        {
            auto* b = bypassParams[(size_t) s->pool];
            const bool on = args.size() > 1 ? (bool) arg (1) : b->getValue() < 0.5f;
            b->beginChangeGesture(); b->setValueNotifyingHost (on ? 1.0f : 0.0f); b->endChangeGesture();
            dirty = true;
        }
        structural = false;
    }
    else if (op == "reset")
    {
        if (auto* s = model.find (arg (0).toString())) { resetPoolToDefaults (s->pool, s->type); dirty = true; }
        structural = false;
    }
    else if (op == "state")
        structural = false, markDirty = false;

    if (op != "select" && op != "state") commitHistory();
    if (structural) structureChanged (markDirty);
    else if (onStructureChanged && op != "state") onStructureChanged();
    return describeState();
}

//==============================================================================
juce::var RackSuiteProcessor::presetOp (const juce::String& op, const juce::Array<juce::var>& args)
{
    auto arg = [&] (int i) { return i < args.size() ? args[i] : juce::var(); };
    if (isUnit()) return op == "list" ? juce::var (juce::Array<juce::var>()) : describeState();   // solo presets de equipo
    auto entries = PresetManager::list();

    auto loadEntry = [this] (const PresetManager::Entry& e)
    {
        const auto json = e.factory ? PresetManager::factoryJson (e.name) : e.file.loadFileAsString();
        if (json.isNotEmpty()) loadJson (json);
    };

    if (op == "list")
    {
        juce::Array<juce::var> arr;
        for (auto& e : entries)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("name", e.name); o->setProperty ("factory", e.factory);
            arr.add (o);
        }
        return arr;
    }
    if (op == "load")
    {
        for (auto& e : entries) if (e.name == arg (0).toString()) { loadEntry (e); break; }
    }
    else if (op == "next" || op == "prev")
    {
        int cur = -1;
        for (int i = 0; i < entries.size(); ++i) if (entries[i].name == presetName) cur = i;
        if (! entries.isEmpty())
        {
            const int nxt = (cur + (op == "next" ? 1 : entries.size() - 1)) % entries.size();
            loadEntry (entries[juce::jmax (0, nxt)]);
        }
    }
    else if (op == "save" || op == "saveAs")
    {
        if (op == "saveAs" && arg (0).toString().trim().isNotEmpty()) presetName = arg (0).toString().trim().toUpperCase();
        if (PresetManager::saveUser (presetName, toJson (false))) dirty = false;
        syncHistory();
    }
    else if (op == "delete")
    {
        PresetManager::removeUser (arg (0).toString());
    }
    else if (op == "rename")
    {
        const auto nn = arg (0).toString().trim().toUpperCase();
        if (nn.isNotEmpty())
        {
            PresetManager::renameUser (presetName, nn);
            presetName = nn;
            syncHistory();
        }
    }
    else if (op == "init")
    {
        loadJson (R"({ "version": 1, "preset": { "name": "INIT" }, "split": false, "chain": { "pre": [], "a": [], "b": [], "post": [] } })");
    }
    if (op == "load" || op == "next" || op == "prev" || op == "init") commitHistory();
    if (onStructureChanged) onStructureChanged();
    return describeState();
}

//==============================================================================
void RackSuiteProcessor::flareOp (const juce::String& op, const juce::Array<juce::var>& args, std::function<void (juce::var)> done)
{
    auto arg = [&] (int i) { return i < args.size() ? args[i] : juce::var(); };
    const juce::String id = arg (0).toString();
    const bool amp = arg (1).toString() != "ir";
    auto* slot = model.find (id);
    if (slot == nullptr || slot->type != RackType::flare) { done (describeState()); return; }

    auto applyFile = [this, id, amp, done] (const juce::String& fileName, const juce::String& path, juce::MemoryBlock data)
    {
        auto* s = model.find (id);
        if (s == nullptr) { done (describeState()); return; }
        FileRef f;
        f.fileName = fileName; f.path = path; f.data = std::move (data);
        f.label = juce::File::createFileWithoutCheckingPath ("/" + fileName).getFileNameWithoutExtension().replaceCharacter ('_', ' ').toUpperCase();
        f.detail = amp ? "..." : "";
        (amp ? s->amp : s->ir) = f;
        dirty = true;
        loadFlareFiles (*s, amp, ! amp);
        commitHistory();
        if (onStructureChanged) onStructureChanged();
        done (describeState());
    };

    if (op == "browse")
    {
        auto chooser = std::make_shared<juce::FileChooser> (language::isSpanish() ? (amp ? "Cargar modelo NAM" : "Cargar IR de gabinete") : (amp ? "Load NAM model" : "Load cabinet IR"), juce::File(), amp ? "*.nam" : "*.wav;*.aif;*.aiff");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [chooser, applyFile, done, this] (const juce::FileChooser& fc)
                              {
                                  const auto file = fc.getResult();
                                  if (! file.existsAsFile()) { done (describeState()); return; }
                                  juce::MemoryBlock mb; file.loadFileAsData (mb);
                                  applyFile (file.getFileName(), file.getFullPathName(), std::move (mb));
                              });
        return;
    }
    if (op == "data")
    {
        juce::MemoryBlock mb; mb.fromBase64Encoding (arg (3).toString());
        applyFile (arg (2).toString(), {}, std::move (mb));
        return;
    }
    if (op == "rename")
    {
        (amp ? slot->amp : slot->ir).label = arg (2).toString().toUpperCase();
        dirty = true;
    }
    else if (op == "eject")
    {
        (amp ? slot->amp : slot->ir) = FileRef();
        if (auto* fl = dynamic_cast<FlareProcessor*> (engine.rack (id).get())) { if (amp) fl->ejectModel(); else fl->ejectIR(); }
        dirty = true;
    }
    commitHistory();
    if (onStructureChanged) onStructureChanged();
    done (describeState());
}

//==============================================================================
juce::var RackSuiteProcessor::rackPresetOp (const juce::String& op, const juce::Array<juce::var>& args)
{
    auto arg = [&] (int i) { return i < args.size() ? args[i] : juce::var(); };
    auto* slot = model.find (arg (0).toString());
    if (slot == nullptr) return op == "list" ? juce::var (juce::Array<juce::var>()) : describeState();
    const auto& spec = SpecRegistry::get().rack (slot->type);
    const auto name = arg (1).toString().trim().toUpperCase();

    if (op == "list")
    {
        juce::Array<juce::var> arr;
        for (auto& e : RackPresetManager::list (spec.key))
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("name", e.name); o->setProperty ("factory", e.factory);
            arr.add (o);
        }
        return arr;
    }
    if (op == "load")
    {
        const auto prm = RackPresetManager::load (spec.key, arg (1).toString());
        if (prm.isObject())
        {
            // lo que el preset no nombra vuelve a su valor por defecto: el preset describe el equipo entero
            for (size_t i = 0; i < spec.params.size(); ++i)
            {
                const auto& ps = spec.params[i];
                juce::var val = prm[ps.id.toRawUTF8()];
                if (val.isVoid()) val = prm[(spec.key + "." + ps.id).toRawUTF8()];
                const float pos = val.isVoid() ? ps.def : decodeValue (ps, val, false);
                auto* p = poolParams[(size_t) slot->pool][i];
                if (std::abs (p->getValue() - pos) > 1.0e-6f)
                {
                    p->beginChangeGesture(); p->setValueNotifyingHost (pos); p->endChangeGesture();
                }
            }
            slot->rackPreset = arg (1).toString();
            slot->rackPresetDirty = false;
            dirty = true;
            commitHistory();
        }
    }
    else if (op == "save" && name.isNotEmpty())
    {
        auto* o = new juce::DynamicObject();
        for (size_t i = 0; i < spec.params.size(); ++i)
            o->setProperty (spec.params[i].id, encodeValue (spec.params[i], poolParams[(size_t) slot->pool][i]->getValue(), false));
        if (RackPresetManager::saveUser (spec.key, name, juce::var (o)))
        {
            slot->rackPreset = name;
            slot->rackPresetDirty = false;
            syncHistory();
        }
    }
    else if (op == "delete")
    {
        RackPresetManager::removeUser (spec.key, arg (1).toString());
        if (slot->rackPreset == arg (1).toString()) { slot->rackPreset = {}; slot->rackPresetDirty = false; syncHistory(); }
    }
    if (onStructureChanged) onStructureChanged();
    return describeState();
}

//==============================================================================
juce::String RackSuiteProcessor::toJson (bool includeUi) const { return toJsonImpl (includeUi, FileMode::embed); }

juce::String RackSuiteProcessor::toJsonImpl (bool includeUi, FileMode mode) const
{
    FileCache* cache = mode == FileMode::cache ? &fileCache : nullptr;
    const auto& reg = SpecRegistry::get();
    auto* root = new juce::DynamicObject();
    root->setProperty ("version", 1);
    { auto* p = new juce::DynamicObject(); p->setProperty ("name", presetName); root->setProperty ("preset", p); }
    root->setProperty ("split", model.split);
    {
        auto* io = new juce::DynamicObject();
        io->setProperty ("in", inModeNames[inMode.load()]);
        io->setProperty ("out", outModeNames[outMode.load()]);
        root->setProperty ("io", io);
    }

    auto* chain = new juce::DynamicObject();
    for (Seg s : { Seg::pre, Seg::a, Seg::b, Seg::post })
    {
        juce::Array<juce::var> arr;
        for (auto& slot : model.seg (s))
        {
            const auto& spec = reg.rack (slot.type);
            auto* so = new juce::DynamicObject();
            so->setProperty ("id", slot.id);
            so->setProperty ("type", spec.key);
            so->setProperty ("pool", slot.pool);   // la automatizacion de la DAW sigue a su ranura
            if (slot.rackPreset.isNotEmpty())
            {
                so->setProperty ("rackPreset", slot.rackPreset);
                so->setProperty ("rackPresetDirty", slot.rackPresetDirty);
            }
            so->setProperty ("bypass", bypassParams[(size_t) slot.pool]->getValue() >= 0.5f);
            auto* prm = new juce::DynamicObject();
            for (size_t i = 0; i < spec.params.size(); ++i)
                prm->setProperty (spec.key + "." + spec.params[i].id, encodeValue (spec.params[i], poolParams[(size_t) slot.pool][i]->getValue(), false));
            so->setProperty ("params", prm);
            if (slot.type == RackType::flare)
            {
                auto* files = new juce::DynamicObject();
                if (! slot.amp.empty()) files->setProperty ("amp", fileToVar (slot.amp, true, cache));
                if (! slot.ir.empty())  files->setProperty ("ir", fileToVar (slot.ir, true, cache));
                so->setProperty ("files", files);
            }
            arr.add (so);
        }
        chain->setProperty (segName (s), arr);
    }
    root->setProperty ("chain", chain);

    auto routing = [] (const RackSpec& spec, const std::array<PositionParameter*, SpecRegistry::maxParamsPerRack>& prms, bool prism)
    {
        auto* o = new juce::DynamicObject();
        for (size_t i = 0; i < spec.params.size(); ++i)
            o->setProperty (spec.params[i].id, encodeValue (spec.params[i], prms[i]->getValue(), prism && spec.params[i].id == "mode"));
        return o;
    };
    root->setProperty ("xo", routing (reg.prism(), prismParams, true));
    root->setProperty ("mix", routing (reg.equinox(), equinoxParams, false));

    if (includeUi)
    {
        auto* ui = new juce::DynamicObject();
        if (model.sel.has_value())
        {
            auto* sel = new juce::DynamicObject();
            sel->setProperty ("seg", segName (model.sel->seg));
            sel->setProperty ("i", model.sel->index);
            ui->setProperty ("selected", sel);
        }
        ui->setProperty ("scale", uiScale);
        ui->setProperty ("vuRef", vuRef);
        root->setProperty ("ui", ui);
    }
    return juce::JSON::toString (juce::var (root), true);
}

juce::var RackSuiteProcessor::unitState (const juce::var& v) const
{
    const auto key = rackKey (unitType);
    juce::var slot;
    for (Seg s : { Seg::pre, Seg::a, Seg::b, Seg::post })
        if (auto* arr = v["chain"][segName (s).toRawUTF8()].getArray())
            for (auto& sv : *arr)
                if (slot.isVoid() && sv["type"].toString() == key) slot = sv.clone();
    if (slot.isVoid()) slot = new juce::DynamicObject();
    slot.getDynamicObject()->setProperty ("type", key);
    slot.getDynamicObject()->setProperty ("id", "s1");
    slot.getDynamicObject()->setProperty ("pool", 0);

    auto* chain = new juce::DynamicObject();
    chain->setProperty ("pre", juce::Array<juce::var> { slot });
    auto* o = new juce::DynamicObject();
    o->setProperty ("version", 1);
    o->setProperty ("chain", chain);
    o->setProperty ("ui", v["ui"]);
    return o;
}

bool RackSuiteProcessor::loadJson (const juce::String& json, bool keepUi)
{
    auto v = juce::JSON::parse (json);
    if (! v.isObject()) return false;
    if (isUnit()) v = unitState (v);
    const juce::ScopedLock sl (stateLock);
    const auto& reg = SpecRegistry::get();
    const auto prevSel = model.sel;
    std::map<juce::String, Slot> previous;   // para no recargar modelos NAM / IR identicos (deshacer)
    for (auto& sg : model.segs) for (auto& old : sg) previous[old.id] = old;

    // ranuras pedidas por el estado (para que la automatizacion de la DAW siga a cada equipo)
    std::set<int> reserved;
    for (Seg s : { Seg::pre, Seg::a, Seg::b, Seg::post })
        if (auto* arr = v["chain"][segName (s).toRawUTF8()].getArray())
            for (auto& sv : *arr)
                if (sv.hasProperty ("pool")) { const int p = (int) sv["pool"]; if (p >= 0 && p < ChainModel::poolSize) reserved.insert (p); }
    auto poolUsed = [this] (int p) { for (auto& sg : model.segs) for (auto& x : sg) if (x.pool == p) return true; return false; };

    model.clear();
    int maxId = 0;
    for (Seg s : { Seg::pre, Seg::a, Seg::b, Seg::post })
    {
        auto* arr = v["chain"][segName (s).toRawUTF8()].getArray();
        if (arr == nullptr) continue;
        for (auto& sv : *arr)
        {
            const auto t = rackTypeFromKey (sv["type"].toString());
            if (t == RackType::none || (int) t >= numRackTypes || model.atLimit()) continue;
            if ((s == Seg::a || s == Seg::b) && (int) model.seg (s).size() >= ChainModel::maxPerPath) continue;
            Slot slot;
            slot.type = t;
            slot.pool = -1;
            if (sv.hasProperty ("pool"))
            {
                const int want = (int) sv["pool"];
                if (want >= 0 && want < ChainModel::poolSize && ! poolUsed (want)) slot.pool = want;
            }
            if (slot.pool < 0)
                for (int p = 0; p < ChainModel::poolSize && slot.pool < 0; ++p)
                    if (! poolUsed (p) && reserved.count (p) == 0) slot.pool = p;
            if (slot.pool < 0) slot.pool = model.allocatePool();
            slot.rackPreset = sv["rackPreset"].toString();
            slot.rackPresetDirty = (bool) sv.getProperty ("rackPresetDirty", false);
            slot.id = sv["id"].toString();
            if (slot.id.isEmpty() || model.find (slot.id) != nullptr) slot.id = model.newId();
            maxId = juce::jmax (maxId, slot.id.substring (1).getIntValue());
            const auto& spec = reg.rack (t);
            for (int i = 0; i < SpecRegistry::maxParamsPerRack; ++i)
                poolParams[(size_t) slot.pool][(size_t) i]->setValueNotifyingHost (i < (int) spec.params.size() ? spec.params[(size_t) i].def : 0.0f);
            if (auto* po = sv["params"].getDynamicObject())
                for (auto& prop : po->getProperties())
                {
                    auto key = prop.name.toString();
                    if (key.contains (".")) key = key.fromFirstOccurrenceOf (".", false, false);
                    const int idx = spec.indexOf (key);
                    if (idx >= 0) poolParams[(size_t) slot.pool][(size_t) idx]->setValueNotifyingHost (decodeValue (spec.params[(size_t) idx], prop.value, false));
                }
            bypassParams[(size_t) slot.pool]->setValueNotifyingHost ((bool) sv.getProperty ("bypass", false) ? 1.0f : 0.0f);
            if (t == RackType::flare)
            {
                slot.amp = varToFile (sv["files"]["amp"], &fileCache);
                slot.ir = varToFile (sv["files"]["ir"], &fileCache);
            }
            model.seg (s).push_back (slot);
        }
    }
    model.nextIdCounter = maxId + 1;
    model.split = (bool) v.getProperty ("split", false);
    // sin "io" (presets anteriores): estereo/estereo
    {
        int im = inStereo, om = outStereo;
        for (int i = 0; i < numInModes; ++i) if (v["io"]["in"].toString().equalsIgnoreCase (inModeNames[i])) im = i;
        for (int i = 0; i < numOutModes; ++i) if (v["io"]["out"].toString().equalsIgnoreCase (outModeNames[i])) om = i;
        inMode = im; outMode = om;
    }

    auto routing = [&] (const RackSpec& spec, const std::array<PositionParameter*, SpecRegistry::maxParamsPerRack>& prms, const juce::var& o, bool prism)
    {
        for (size_t i = 0; i < spec.params.size(); ++i)
        {
            const auto& ps = spec.params[i];
            const float pos = o.hasProperty (ps.id) ? decodeValue (ps, o[ps.id.toRawUTF8()], prism && ps.id == "mode") : ps.def;
            prms[i]->setValueNotifyingHost (pos);
        }
    };
    routing (reg.prism(), prismParams, v["xo"], true);
    routing (reg.equinox(), equinoxParams, v["mix"], false);

    presetName = v["preset"]["name"].toString();
    if (presetName.isEmpty()) presetName = "INIT";
    if (keepUi) model.sel = prevSel;
    else
    {
        const auto& sel = v["ui"]["selected"];
        if (auto sg = segFromName (sel["seg"].toString())) model.sel = Selection { *sg, (int) sel["i"] };
        if (v["ui"].hasProperty ("scale")) uiScale = (float) (double) v["ui"]["scale"];
        if (v["ui"].hasProperty ("vuRef")) vuRef = (float) (double) v["ui"]["vuRef"];
    }
    model.validateSelection();

    structureChanged (false);
    dirty = false;
    if (engine.isPrepared())
        for (auto& s : model.segs)
            for (auto& slot : s)
                if (slot.type == RackType::flare)
                {
                    // el mismo equipo (misma id) con el mismo archivo ya cargado: no se recarga
                    bool amp = true, ir = true;
                    if (auto it = previous.find (slot.id); it != previous.end() && it->second.type == RackType::flare)
                    {
                        if (it->second.amp.data == slot.amp.data && ! it->second.amp.detail.startsWith ("ERROR")) { amp = false; slot.amp.detail = it->second.amp.detail; }
                        if (it->second.ir.data == slot.ir.data) { ir = false; slot.ir.detail = it->second.ir.detail; }
                    }
                    if (amp || ir) loadFlareFiles (slot, amp, ir);
                    // sin archivo en el estado: vaciar la bahia (la instancia puede venir de antes)
                    if (auto* fl = dynamic_cast<FlareProcessor*> (engine.rack (slot.id).get()))
                    {
                        if (slot.amp.data.isEmpty() && fl->hasModel()) fl->ejectModel();
                        if (slot.ir.data.isEmpty()) fl->ejectIR();
                    }
                }
    if (onStructureChanged) onStructureChanged();
    return true;
}

void RackSuiteProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto json = toJson (true);
    destData.replaceAll (json.toRawUTF8(), json.getNumBytesAsUTF8());
}

void RackSuiteProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    loadJson (juce::String::fromUTF8 (static_cast<const char*> (data), sizeInBytes));
    resetHistory();
}

#if RS_HEADLESS_TESTS
juce::AudioProcessorEditor* RackSuiteProcessor::createEditor() { return nullptr; }   // pruebas sin interfaz
#else
juce::AudioProcessorEditor* RackSuiteProcessor::createEditor() { return new RackSuiteEditor (*this); }
#endif
} // namespace rs

#if ! RS_UNIT_CORE   // los plugins sueltos definen el suyo en source/unit/Unit.cpp
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new rs::RackSuiteProcessor(); }
#endif
