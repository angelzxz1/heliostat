#include "Presets.h"
#include "../Product.h"
#include <BinaryData.h>

namespace rs
{
namespace
{
// Los valores van en unidades reales; lo que falta toma el valor por defecto del equipo.
const char* const crunch = R"({
  "version": 1, "preset": { "name": "CRUNCH LEAD · DOBLE CAMINO" }, "split": true,
  "chain": {
    "pre":  [ { "id": "s1", "type": "eclipse" }, { "id": "s2", "type": "flare" } ],
    "a":    [ { "id": "s3", "type": "twilight" }, { "id": "s4", "type": "corona" } ],
    "b":    [ { "id": "s5", "type": "aurora" }, { "id": "s6", "type": "horizon" } ],
    "post": [ { "id": "s7", "type": "solstice" }, { "id": "s8", "type": "zenith" } ] },
  "xo":  { "mode": "full", "swap": false, "freq": 800, "slope": 24, "trim": 0, "send_a": 1.2, "send_b": 1.2, "phase_a": false, "phase_b": false },
  "mix": { "balance": 0.4, "level_a": 1.2, "level_b": 0.0, "pan_a": -30, "pan_b": 30, "align_a": 0, "align_b": 1.0,
           "phase_a": false, "phase_b": true, "mute_a": false, "mute_b": false, "solo_a": false, "solo_b": false },
  "ui": { "selected": { "seg": "pre", "i": 1 } } })";

const char* const mixBus = R"({
  "version": 1, "preset": { "name": "MIX BUS" }, "split": false,
  "chain": { "pre": [], "a": [], "b": [],
    "post": [ { "id": "s1", "type": "solstice", "params": { "solstice.ratio": 2, "solstice.threshold": -14, "solstice.attack": 10, "solstice.makeup": 3 } },
              { "id": "s2", "type": "horizon" },
              { "id": "s3", "type": "zenith" } ] },
  "ui": { "selected": { "seg": "post", "i": 0 } } })";

const char* const voz = R"({
  "version": 1, "preset": { "name": "VOZ" }, "split": true,
  "chain": {
    "pre": [ { "id": "s1", "type": "eclipse", "params": { "eclipse.threshold": -50, "eclipse.range": 20 } },
             { "id": "s2", "type": "dusk" },
             { "id": "s3", "type": "solstice", "params": { "solstice.ratio": 4, "solstice.attack": 1 } } ],
    "a": [],
    "b": [ { "id": "s4", "type": "corona", "params": { "corona.wet": true, "corona.type": "PLATE" } } ],
    "post": [] },
  "xo":  { "mode": "full", "send_a": 0, "send_b": 0 },
  "mix": { "balance": 0.5, "level_a": 0, "level_b": -6, "pan_a": 0, "pan_b": 0, "align_b": 0, "phase_b": false },
  "ui": { "selected": { "seg": "pre", "i": 0 } } })";

const char* const master = R"({
  "version": 1, "preset": { "name": "MASTER" }, "split": false,
  "chain": { "pre": [], "a": [], "b": [],
    "post": [ { "id": "s1", "type": "horizon" },
              { "id": "s2", "type": "solstice", "params": { "solstice.ratio": 1.5, "solstice.threshold": -10, "solstice.attack": 10, "solstice.makeup": 1 } },
              { "id": "s3", "type": "zenith" },
              { "id": "s4", "type": "lumen" } ] },
  "ui": { "selected": { "seg": "post", "i": 3 } } })";

const char* const limpio = R"({
  "version": 1, "preset": { "name": "LIMPIO A/B" }, "split": true,
  "chain": {
    "pre": [ { "id": "s1", "type": "flare" } ],
    "a":   [ { "id": "s2", "type": "solstice", "params": { "solstice.ratio": 4 } } ],
    "b":   [ { "id": "s3", "type": "aurora" }, { "id": "s4", "type": "corona", "params": { "corona.mix": 25 } } ],
    "post": [ { "id": "s5", "type": "halo" } ] },
  "xo":  { "mode": "band", "freq": 800, "slope": 24, "send_a": 0, "send_b": 0 },
  "mix": { "balance": 0.5, "level_a": 0, "level_b": 0, "pan_a": 0, "pan_b": 0, "align_b": 0, "phase_b": false },
  "ui": { "selected": { "seg": "pre", "i": 0 } } })";

// Presets con los equipos de pantalla tactil (Nebula NB-6, Pulsar PS-8)
const char* const masterModerno = R"({
  "version": 1, "preset": { "name": "MASTER MODERNO" }, "split": false,
  "chain": { "pre": [], "a": [], "b": [],
    "post": [ { "id": "s1", "type": "pulsar", "params": { "pulsar.e1_on": true, "pulsar.e1_type": "LOW CUT", "pulsar.e1_freq": 25, "pulsar.e1_slope": 48,
                    "pulsar.e2_on": true, "pulsar.e2_type": "LOW SHELF", "pulsar.e2_freq": 90, "pulsar.e2_gain": 1,
                    "pulsar.e4_on": true, "pulsar.e4_freq": 250, "pulsar.e4_gain": -1.5, "pulsar.e4_q": 0.7, "pulsar.e4_range": -3, "pulsar.e4_thresh": -30,
                    "pulsar.e8_on": true, "pulsar.e8_type": "HIGH SHELF", "pulsar.e8_freq": 12000, "pulsar.e8_gain": 1.5 } },
              { "id": "s2", "type": "nebula", "params": { "nebula.ratio": 2, "nebula.knee": 9, "nebula.auto": true,
                    "nebula.b1_thresh": -24, "nebula.b1_range": -3, "nebula.b2_thresh": -24, "nebula.b2_range": -3,
                    "nebula.b3_thresh": -24, "nebula.b3_range": -3, "nebula.b4_thresh": -24, "nebula.b4_range": -3 } },
              { "id": "s3", "type": "zenith", "params": { "zenith.input": 4, "zenith.ceiling": -1 } },
              { "id": "s4", "type": "lumen" } ] },
  "ui": { "selected": { "seg": "post", "i": 0 } } })";

const char* const vozPro = R"({
  "version": 1, "preset": { "name": "VOZ PRO" }, "split": false,
  "chain": { "pre": [], "a": [], "b": [],
    "post": [ { "id": "s1", "type": "pulsar", "params": { "pulsar.e1_on": true, "pulsar.e1_type": "LOW CUT", "pulsar.e1_freq": 90, "pulsar.e1_slope": 24,
                    "pulsar.e3_on": true, "pulsar.e3_freq": 300, "pulsar.e3_gain": -3, "pulsar.e3_q": 1.2,
                    "pulsar.e6_on": true, "pulsar.e6_freq": 3500, "pulsar.e6_gain": 2,
                    "pulsar.e8_on": true, "pulsar.e8_type": "HIGH SHELF", "pulsar.e8_freq": 12000, "pulsar.e8_gain": 2 } },
              { "id": "s2", "type": "solstice", "params": { "solstice.ratio": 4, "solstice.threshold": -22, "solstice.attack": 3, "solstice.makeup": 6 } },
              { "id": "s3", "type": "nebula", "params": { "nebula.b1_range": 0, "nebula.b2_range": 0, "nebula.b3_range": 0, "nebula.b4_range": 0,
                    "nebula.d1_on": true, "nebula.d1_freq": 6500, "nebula.d1_q": 2, "nebula.d1_thresh": -35, "nebula.d1_range": -8 } },
              { "id": "s4", "type": "corona", "params": { "corona.type": "PLATE", "corona.mix": 18, "corona.predelay": 40, "corona.decay": 1.5 } } ] },
  "ui": { "selected": { "seg": "post", "i": 0 } } })";

const char* const bateria = R"({
  "version": 1, "preset": { "name": "BATERIA" }, "split": true,
  "chain": {
    "pre": [ { "id": "s1", "type": "eclipse", "params": { "eclipse.threshold": -35, "eclipse.range": 60, "eclipse.attack": 0.5, "eclipse.hold": 50, "eclipse.release": 100 } },
             { "id": "s2", "type": "pulsar", "params": { "pulsar.e1_on": true, "pulsar.e1_type": "LOW CUT", "pulsar.e1_freq": 30, "pulsar.e1_slope": 12,
                    "pulsar.e2_on": true, "pulsar.e2_freq": 60, "pulsar.e2_gain": 3, "pulsar.e2_q": 1.4,
                    "pulsar.e3_on": true, "pulsar.e3_freq": 350, "pulsar.e3_gain": -4, "pulsar.e3_q": 2 } } ],
    "a": [ { "id": "s3", "type": "nebula", "params": { "nebula.ratio": 4, "nebula.b1_thresh": -26, "nebula.b1_range": -6, "nebula.b1_attack": 20, "nebula.b1_release": 80,
                    "nebula.b3_thresh": -30, "nebula.b3_range": 3, "nebula.b3_attack": 2 } } ],
    "b": [ { "id": "s4", "type": "solstice", "params": { "solstice.ratio": 8, "solstice.threshold": -30, "solstice.attack": 1, "solstice.release": 100, "solstice.makeup": 12 } } ],
    "post": [ { "id": "s5", "type": "zenith", "params": { "zenith.input": 3 } } ] },
  "xo":  { "mode": "full", "send_a": 0, "send_b": 0 },
  "mix": { "balance": 0.35, "level_a": 0, "level_b": -3, "pan_a": 0, "pan_b": 0, "align_b": 0, "phase_b": false },
  "ui": { "selected": { "seg": "a", "i": 0 } } })";

const char* const bajo = R"({
  "version": 1, "preset": { "name": "BAJO MULTIBANDA" }, "split": false,
  "chain": { "pre": [ { "id": "s1", "type": "meridian", "params": { "meridian.mode": "BASS", "meridian.mute": false } } ], "a": [], "b": [],
    "post": [ { "id": "s2", "type": "nebula", "params": { "nebula.xover1": 100, "nebula.xover2": 700, "nebula.xover3": 3000, "nebula.ratio": 4,
                    "nebula.b1_thresh": -28, "nebula.b1_range": -8, "nebula.b2_thresh": -24, "nebula.b2_range": -6, "nebula.b3_range": -3, "nebula.b4_range": 0 } },
              { "id": "s3", "type": "pulsar", "params": { "pulsar.e1_on": true, "pulsar.e1_type": "LOW CUT", "pulsar.e1_freq": 35, "pulsar.e1_slope": 24,
                    "pulsar.e4_on": true, "pulsar.e4_freq": 800, "pulsar.e4_gain": 2, "pulsar.e4_q": 1 } } ] },
  "ui": { "selected": { "seg": "post", "i": 0 } } })";

struct Factory { const char* name; const char* json; };
const Factory factories[] = {
    { "CRUNCH LEAD · DOBLE CAMINO", crunch }, { "MIX BUS", mixBus }, { "VOZ", voz }, { "MASTER", master }, { "LIMPIO A/B", limpio },
    { "MASTER MODERNO", masterModerno }, { "VOZ PRO", vozPro }, { "BATERIA", bateria }, { "BAJO MULTIBANDA", bajo } };
} // namespace

juce::File PresetManager::userFolder()
{
    if (userFolderOverride() != juce::File()) { userFolderOverride().createDirectory(); return userFolderOverride(); }
#if JUCE_MAC
    auto f = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets").getChildFile (RS_COMPANY_NAME).getChildFile (RS_PRODUCT_NAME);
#else
    auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (RS_PRODUCT_NAME).getChildFile ("Presets");
#endif
    f.createDirectory();
    return f;
}

juce::StringArray PresetManager::factoryNames()
{
    juce::StringArray s;
    for (auto& f : factories) s.add (juce::String::fromUTF8 (f.name));
    return s;
}

juce::String PresetManager::factoryJson (const juce::String& name)
{
    for (auto& f : factories)
        if (juce::String::fromUTF8 (f.name) == name) return juce::String::fromUTF8 (f.json);
    return {};
}

juce::Array<PresetManager::Entry> PresetManager::list()
{
    juce::Array<Entry> out;
    for (auto& n : factoryNames()) out.add ({ n, true, {} });
    auto files = userFolder().findChildFiles (juce::File::findFiles, false, "*.rspreset");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });
    for (auto& f : files)
    {
        const auto v = juce::JSON::parse (f.loadFileAsString());
        auto name = v["preset"]["name"].toString();
        out.add ({ name.isNotEmpty() ? name : f.getFileNameWithoutExtension(), false, f });
    }
    return out;
}

bool PresetManager::saveUser (const juce::String& name, const juce::String& json)
{
    const auto file = userFolder().getChildFile (juce::File::createLegalFileName (name) + ".rspreset");
    return file.replaceWithText (json);
}

bool PresetManager::removeUser (const juce::String& name)
{
    for (auto& e : list())
        if (! e.factory && e.name == name) return e.file.deleteFile();
    return false;
}

bool PresetManager::renameUser (const juce::String& oldName, const juce::String& newName)
{
    for (auto& e : list())
        if (! e.factory && e.name == oldName)
        {
            auto v = juce::JSON::parse (e.file.loadFileAsString());
            if (auto* o = v["preset"].getDynamicObject()) o->setProperty ("name", newName);
            const auto dest = userFolder().getChildFile (juce::File::createLegalFileName (newName) + ".rspreset");
            if (! dest.replaceWithText (juce::JSON::toString (v))) return false;
            if (dest != e.file) e.file.deleteFile();
            return true;
        }
    return false;
}
//==============================================================================
namespace
{
const juce::var& rackFactory()
{
    static const juce::var v = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::rackpresets_json, BinaryData::rackpresets_jsonSize));
    return v;
}
}

juce::File RackPresetManager::userFolder (const juce::String& rackKey)
{
    auto f = PresetManager::userFolder().getChildFile ("Racks").getChildFile (rackKey);
    f.createDirectory();
    return f;
}

juce::Array<RackPresetManager::Entry> RackPresetManager::list (const juce::String& rackKey)
{
    juce::Array<Entry> out;
    if (auto* arr = rackFactory()[rackKey.toRawUTF8()].getArray())
        for (auto& p : *arr) out.add ({ p["name"].toString(), true, {} });
    auto files = userFolder (rackKey).findChildFiles (juce::File::findFiles, false, "*.rsrack");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });
    for (auto& f : files)
    {
        const auto v = juce::JSON::parse (f.loadFileAsString());
        const auto name = v["name"].toString();
        out.add ({ name.isNotEmpty() ? name : f.getFileNameWithoutExtension(), false, f });
    }
    return out;
}

juce::var RackPresetManager::load (const juce::String& rackKey, const juce::String& name)
{
    for (auto& e : list (rackKey))
        if (e.name == name)
        {
            if (e.factory)
            {
                for (auto& p : *rackFactory()[rackKey.toRawUTF8()].getArray())
                    if (p["name"].toString() == name) return p["params"];
                return {};
            }
            return juce::JSON::parse (e.file.loadFileAsString())["params"];
        }
    return {};
}

bool RackPresetManager::saveUser (const juce::String& rackKey, const juce::String& name, const juce::var& params)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("version", 1);
    o->setProperty ("rack", rackKey);
    o->setProperty ("name", name);
    o->setProperty ("params", params);
    const auto file = userFolder (rackKey).getChildFile (juce::File::createLegalFileName (name) + ".rsrack");
    return file.replaceWithText (juce::JSON::toString (juce::var (o)));
}

bool RackPresetManager::removeUser (const juce::String& rackKey, const juce::String& name)
{
    for (auto& e : list (rackKey))
        if (! e.factory && e.name == name) return e.file.deleteFile();
    return false;
}
} // namespace rs
