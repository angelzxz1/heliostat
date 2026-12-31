// Pruebas del procesador completo (sin interfaz): historial deshacer/rehacer, presets por equipo y estado.
#include "host/PluginProcessor.h"
#include "host/Presets.h"
#include "host/Language.h"
#include <juce_core/juce_core.h>
#include <set>

using namespace rs;

namespace
{
juce::Array<juce::var> args (std::initializer_list<juce::var> l) { juce::Array<juce::var> a; for (auto& v : l) a.add (v); return a; }

/** Primer equipo de la cadena (con todos los segmentos). */
juce::var firstSlot (const juce::var& st)
{
    for (auto* seg : { "pre", "a", "b", "post" })
        if (auto* arr = st["segs"][seg].getArray(); arr != nullptr && ! arr->isEmpty()) return arr->getFirst();
    return {};
}
int count (const juce::var& st) { return (int) st["total"]; }

/** Valor (posicion 0..1) de un parametro de la ranura de un equipo, por su id del spec. */
float paramOf (RackSuiteProcessor& p, const juce::var& slot, const juce::String& id)
{
    const auto& spec = SpecRegistry::get().rack (rackTypeFromKey (slot["type"].toString()));
    return (float) p.allParamValues()[("p" + slot["pool"].toString()).toRawUTF8()][spec.indexOf (id)];
}
}

struct HostTests : juce::UnitTest
{
    HostTests() : juce::UnitTest ("Host: historial y presets", "RackSuite") {}

    void runTest() override
    {
        // la carpeta de usuario va a un temporal: las pruebas no tocan los presets reales
        auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("RackSuiteTests-" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
        PresetManager::userFolderOverride() = tmp;

        {
            RackSuiteProcessor p;
            p.prepareToPlay (48000, 512);

            beginTest ("Deshacer / rehacer cambios de la cadena");
            p.presetOp ("init", {});
            auto st = p.chainOp ("insert", args ({ "pulsar" }));
            expectEquals (count (st), 1);
            expect ((bool) st["canUndo"]);
            st = p.chainOp ("insert", args ({ "nebula" }));
            expectEquals (count (st), 2);
            st = p.historyOp ("undo");
            expectEquals (count (st), 1);
            expect ((bool) st["canRedo"]);
            st = p.historyOp ("redo");
            expectEquals (count (st), 2);
            st = p.historyOp ("undo");
            st = p.historyOp ("undo");
            expectEquals (count (st), 0, "dos pasos atras: cadena vacia (INIT)");
            st = p.historyOp ("redo");
            expectEquals (count (st), 1);
            // un cambio nuevo borra el rehacer
            st = p.chainOp ("insert", args ({ "solstice" }));
            expect (! (bool) st["canRedo"]);

            beginTest ("Una edicion de parametro desde la UI se deshace");
            auto slot = firstSlot (st);
            const auto& pspec = SpecRegistry::get().rack (RackType::pulsar);
            const float before = paramOf (p, slot, "e1_freq");
            p.gestureFromUi ((int) slot["pool"], pspec.indexOf ("e1_freq"), true);
            p.setParamFromUi ((int) slot["pool"], pspec.indexOf ("e1_freq"), 0.9f);
            p.gestureFromUi ((int) slot["pool"], pspec.indexOf ("e1_freq"), false);
            expectWithinAbsoluteError (paramOf (p, slot, "e1_freq"), 0.9f, 1.0e-4f);
            p.historyOp ("undo");   // confirma la edicion pendiente y la deshace
            expectWithinAbsoluteError (paramOf (p, slot, "e1_freq"), before, 1.0e-4f);
            p.historyOp ("redo");
            expectWithinAbsoluteError (paramOf (p, slot, "e1_freq"), 0.9f, 1.0e-4f);

            beginTest ("Presets de equipo: lista, carga, modificado, deshacer");
            const auto list = p.rackPresetOp ("list", args ({ slot["id"] }));
            expect (list.size() >= 5, "presets de fabrica de Pulsar");
            st = p.rackPresetOp ("load", args ({ slot["id"], "MASTER TONAL" }));
            slot = firstSlot (st);
            expectEquals (slot["preset"].toString(), juce::String ("MASTER TONAL"));
            expect (! (bool) slot["presetDirty"]);
            expectWithinAbsoluteError (paramOf (p, slot, "e1_on"), 1.0f, 1.0e-4f);
            expectEquals (pspec.params[(size_t) pspec.indexOf ("e1_type")].options[
                (int) std::round (paramOf (p, slot, "e1_type") * (pspec.params[(size_t) pspec.indexOf ("e1_type")].options.size() - 1))], juce::String ("LOW CUT"));
            // lo que el preset no nombra vuelve al valor por defecto (e1_freq estaba en 0.9)
            expect (std::abs (paramOf (p, slot, "e1_freq") - 0.9f) > 0.05f);
            p.setParamFromUi ((int) slot["pool"], pspec.indexOf ("e2_gain"), 0.8f);
            expect ((bool) firstSlot (p.describeState())["presetDirty"], "tocar una perilla marca el preset como modificado");
            st = p.historyOp ("undo");   // deshace la edicion
            st = p.historyOp ("undo");   // deshace la carga del preset
            expectWithinAbsoluteError (paramOf (p, firstSlot (st), "e1_freq"), 0.9f, 1.0e-4f);
            expect (firstSlot (st)["preset"].toString().isEmpty());

            beginTest ("Presets de equipo de usuario: guardar y borrar");
            st = p.rackPresetOp ("save", args ({ slot["id"], "mi brillo" }));
            expectEquals (firstSlot (st)["preset"].toString(), juce::String ("MI BRILLO"));
            expect (tmp.getChildFile ("Racks/pulsar").findChildFiles (juce::File::findFiles, false, "*.rsrack").size() == 1);
            bool found = false;
            const auto userList = p.rackPresetOp ("list", args ({ slot["id"] }));   // el var debe vivir durante el bucle
            for (auto& e : *userList.getArray())
                found |= e["name"].toString() == "MI BRILLO" && ! (bool) e["factory"];
            expect (found);
            p.rackPresetOp ("delete", args ({ slot["id"], "MI BRILLO" }));
            expect (tmp.getChildFile ("Racks/pulsar").findChildFiles (juce::File::findFiles, false, "*.rsrack").isEmpty());

            beginTest ("Estado: ranuras y preset de equipo sobreviven al guardar/cargar");
            p.rackPresetOp ("load", args ({ slot["id"], "BOMBO" }));
            p.chainOp ("insert", args ({ "nebula" }));
            juce::MemoryBlock mb;
            p.getStateInformation (mb);
            const auto pools = [] (const juce::var& s)
            {
                juce::StringArray r;
                for (auto* seg : { "pre", "a", "b", "post" })
                    for (auto& x : *s["segs"][seg].getArray()) r.add (x["type"].toString() + "@" + x["pool"].toString() + "/" + x["preset"].toString());
                return r.joinIntoString (",");
            };
            const auto a = pools (p.describeState());

            RackSuiteProcessor q;
            q.prepareToPlay (48000, 512);
            q.setStateInformation (mb.getData(), (int) mb.getSize());
            expectEquals (pools (q.describeState()), a);
            expect (! (bool) q.describeState()["canUndo"], "un estado cargado empieza sin historial");
            // los valores de cada ranura vienen con ella
            const auto sa = firstSlot (p.describeState()), sb = firstSlot (q.describeState());
            for (auto* id : { "e1_on", "e1_type", "e1_freq", "e2_gain", "output" })
                expectWithinAbsoluteError (paramOf (q, sb, id), paramOf (p, sa, id), 1.0e-4f, id);
        }

        {
            beginTest ("Idioma: se guarda, ignora valores desconocidos y no cambia nada de la sesion");
            language::set ("es");
            expect (language::isSpanish());
            RackSuiteProcessor es;
            const auto a = es.toJson (true);
            const auto nameEs = es.getParameters()[0]->getName (64);
            language::set ("en");
            expectEquals (language::get(), juce::String ("en"));
            RackSuiteProcessor en;
            expectEquals (en.toJson (true), a, "la sesion guardada es la misma en los dos idiomas");
            expectEquals (en.getParameters()[0]->getName (64), nameEs);
            language::set ("fr");
            expectEquals (language::get(), juce::String ("en"));
            language::file().replaceWithText ("???");
            const auto l = language::get();   // archivo danado: el idioma de Windows
            expect (l == "en" || l == "es");
            language::file().deleteFile();
        }

        {
            beginTest ("Entrada / salida: disposiciones mono y estereo");
            RackSuiteProcessor p;
            using CS = juce::AudioChannelSet;
            auto layout = [] (CS in, CS out) { juce::AudioProcessor::BusesLayout l; l.inputBuses.add (in); l.outputBuses.add (out); l.inputBuses.add (CS::disabled()); return l; };
            expect (p.checkBusesLayoutSupported (layout (CS::mono(), CS::mono())));
            expect (p.checkBusesLayoutSupported (layout (CS::mono(), CS::stereo())));
            expect (p.checkBusesLayoutSupported (layout (CS::stereo(), CS::stereo())));
            expect (p.checkBusesLayoutSupported (layout (CS::stereo(), CS::mono())));
            expect (! p.checkBusesLayoutSupported (layout (CS::create5point1(), CS::stereo())));

            // cadena vacia: lo que sale es lo que entra, despues de los selectores
            p.prepareToPlay (48000, 256);
            p.presetOp ("init", {});
            auto run = [&p] (float l, float r, float& outL, float& outR)
            {
                juce::AudioBuffer<float> b (2, 256);
                b.clear();
                for (int i = 0; i < 256; ++i) { b.setSample (0, i, l); b.setSample (1, i, r); }
                juce::MidiBuffer midi;
                for (int k = 0; k < 20; ++k)   // pasa el fundido de los cambios de grafo
                {
                    for (int i = 0; i < 256; ++i) { b.setSample (0, i, l); b.setSample (1, i, r); }
                    p.processBlock (b, midi);
                }
                outL = b.getSample (0, 255); outR = b.getSample (1, 255);
            };
            float L, R;
            run (0.5f, 0.0f, L, R);
            expect (std::abs (L - 0.5f) < 1.0e-4f && std::abs (R) < 1.0e-4f, "STEREO pasa L y R tal cual: " + juce::String (L) + " / " + juce::String (R));
            p.chainOp ("io", args ({ "in", "LEFT" }));
            run (0.5f, 0.0f, L, R);
            expect (std::abs (L - 0.5f) < 1.0e-4f && std::abs (R - 0.5f) < 1.0e-4f, "LEFT: la entrada 1 en ambos lados");
            p.chainOp ("io", args ({ "in", "RIGHT" }));
            run (0.5f, 0.25f, L, R);
            expect (std::abs (L - 0.25f) < 1.0e-4f && std::abs (R - 0.25f) < 1.0e-4f, "RIGHT");
            p.chainOp ("io", args ({ "in", "MONO" }));
            run (0.5f, 0.0f, L, R);
            expect (std::abs (L - 0.25f) < 1.0e-4f && std::abs (R - 0.25f) < 1.0e-4f, "MONO = (L+R)/2");
            p.chainOp ("io", args ({ "in", "STEREO" }));
            p.chainOp ("io", args ({ "out", "MONO" }));
            run (0.5f, 0.0f, L, R);
            expect (std::abs (L - 0.25f) < 1.0e-4f && std::abs (R - 0.25f) < 1.0e-4f, "salida MONO");
            run (0.5f, 0.5f, L, R);
            expect (std::abs (L - 0.5f) < 1.0e-4f, "un centro mono conserva su nivel");

            beginTest ("Entrada / salida: estado, presets y deshacer");
            auto st = p.chainOp ("io", args ({ "in", "LEFT" }));
            expectEquals (st["io"]["in"].toString(), juce::String ("LEFT"));
            expectEquals (st["io"]["out"].toString(), juce::String ("MONO"));
            st = p.historyOp ("undo");
            expectEquals (st["io"]["in"].toString(), juce::String ("STEREO"));
            st = p.historyOp ("redo");
            expectEquals (st["io"]["in"].toString(), juce::String ("LEFT"));
            juce::MemoryBlock mb; p.getStateInformation (mb);
            RackSuiteProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
            expectEquals (q.describeState()["io"]["in"].toString(), juce::String ("LEFT"));
            expectEquals (q.describeState()["io"]["out"].toString(), juce::String ("MONO"));
            // un preset sin "io" (los de fabrica) vuelve a estereo
            q.presetOp ("load", args ({ "MIX BUS" }));
            expectEquals (q.describeState()["io"]["in"].toString(), juce::String ("STEREO"));
            expectEquals (q.describeState()["io"]["out"].toString(), juce::String ("STEREO"));
        }

        beginTest ("Texto de la DAW: escribir el valor mostrado devuelve el mismo valor, en todos los parametros");
        {
            const auto& reg = SpecRegistry::get();
            auto check = [this] (const RackSpec& r)
            {
                for (int i = 0; i < (int) r.params.size(); ++i)
                {
                    PositionParameter p ("t", r, i);
                    for (int k = 0; k <= 1000; ++k)
                    {
                        const auto a = p.getText ((float) k / 1000.0f, 100);
                        const auto b = p.getText (p.getValueForText (a), 100);
                        expect (a == b, r.key + "." + r.params[(size_t) i].id + " " + a + " -> " + b);
                    }
                }
            };
            for (auto& r : reg.racks()) check (r);
            check (reg.prism()); check (reg.equinox());
        }

        for (int ti = 0; ti < numRackTypes; ++ti)
        {
            const auto type = (RackType) ti;
            const auto& spec = SpecRegistry::get().rack (type);
            beginTest ("Plugin suelto " + spec.name + ": parametros, sonido identico al de la cadena, estado y presets");

            RackSuiteProcessor u (type);
            expectEquals (u.getName(), "Heliostat " + spec.name);
            // la DAW ve solo los parametros del equipo, con ids unicos, mas el bypass
            expectEquals (u.getParameters().size(), (int) spec.params.size() + 1);
            std::set<juce::String> ids;
            for (auto* p : u.getParameters())
            {
                auto* pp = dynamic_cast<PositionParameter*> (p);
                expect (pp != nullptr && ids.insert (pp->paramID).second);
                expect (pp->getName (100).isNotEmpty() && ! pp->getName (100).contains ("01"), pp->getName (100));
            }
            expect (u.getBypassParameter() != nullptr && u.getBypassParameter()->getName (100) == "BYPASS");
            expectEquals (u.getBusCount (true), type == RackType::solstice || type == RackType::eclipse ? 2 : 1);

            RackSuiteProcessor h;
            h.presetOp ("init", {});
            h.chainOp ("insert", args ({ spec.key }));
            const auto hs = firstSlot (h.describeState()), us = firstSlot (u.describeState());
            expectEquals (us["type"].toString(), spec.key);

            // mismo preset en los dos: tienen que sonar igual, muestra por muestra
            const auto list = u.rackPresetOp ("list", args ({ us["id"] }));
            expect (list.getArray() != nullptr && ! list.getArray()->isEmpty());
            const auto preset = (*list.getArray())[0]["name"].toString();
            u.rackPresetOp ("load", args ({ us["id"], preset }));
            h.rackPresetOp ("load", args ({ hs["id"], preset }));
            if (type == RackType::twilight)   // la deriva de la cinta es aleatoria en cada instancia
                for (auto* p : { &u, &h }) p->setParamFromUi (firstSlot (p->describeState())["pool"], spec.indexOf ("wow"), 0.0f);
            u.prepareToPlay (48000, 256); h.prepareToPlay (48000, 256);
            expectEquals (u.getLatencySamples(), h.getLatencySamples());
            double diff = 0, energy = 0;
            bool finite = true;
            juce::Random rnd (7);
            juce::MidiBuffer midi;
            for (int k = 0; k < 40; ++k)
            {
                juce::AudioBuffer<float> x (u.getTotalNumInputChannels(), 256), y (h.getTotalNumInputChannels(), 256);
                x.clear(); y.clear();
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 256; ++i)
                    {
                        const float v = 0.3f * std::sin (0.03f * (float) (k * 256 + i)) + 0.1f * (rnd.nextFloat() - 0.5f);
                        x.setSample (c, i, v); y.setSample (c, i, v);
                    }
                u.processBlock (x, midi); h.processBlock (y, midi);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 256; ++i)
                    {
                        const float p = x.getSample (c, i), q = y.getSample (c, i);
                        finite = finite && std::isfinite (p);
                        diff = juce::jmax (diff, (double) std::abs (p - q)); energy += p * p;
                    }
            }
            expect (finite && diff < 1.0e-5, "diferencia " + juce::String (diff));
            if (type != RackType::meridian) expect (energy > 0.0, "sale sonido");   // el afinador puede silenciar

            // cadena bloqueada, historial y estado
            expectEquals (count (u.chainOp ("insert", args ({ "corona" }))), 1);
            expectEquals (count (u.chainOp ("remove", args ({ us["id"] }))), 1);
            u.setParamFromUi (0, 0, 0.123f);
            expect ((bool) firstSlot (u.describeState())["presetDirty"]);
            juce::MemoryBlock mb; u.getStateInformation (mb);
            RackSuiteProcessor w (type);
            w.setStateInformation (mb.getData(), (int) mb.getSize());
            const auto pu = u.allParamValues(), pw = w.allParamValues();
            for (int i = 0; i < (int) spec.params.size(); ++i)
                expectWithinAbsoluteError ((float) pw["p0"][i], (float) pu["p0"][i], spec.params[(size_t) i].kind == ParamKind::knob ? 1.0e-3f : 0.51f, spec.params[(size_t) i].id);
            expectEquals (firstSlot (w.describeState())["preset"].toString(), preset);
            u.historyOp ("undo");
            expect ((bool) u.describeState()["canRedo"] && ! (bool) firstSlot (u.describeState())["presetDirty"]);

            // el estado de otro equipo (o de Heliostat) no lo convierte en otra cosa
            RackSuiteProcessor other (type == RackType::halo ? RackType::lumen : RackType::halo);
            other.getStateInformation (mb);
            w.setStateInformation (mb.getData(), (int) mb.getSize());
            expectEquals (count (w.describeState()), 1);
            expectEquals (firstSlot (w.describeState())["type"].toString(), spec.key);
        }

        PresetManager::userFolderOverride() = juce::File();
        tmp.deleteRecursively();
    }
};
static HostTests hostTests;
