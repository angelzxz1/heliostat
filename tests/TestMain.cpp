// Pruebas del nucleo: tapers, Prism (suma plana), curva del compresor, reglas de la cadena, robustez.
#include "core/RackProcessor.h"
#include "routing/Routing.h"
#include "host/ChainModel.h"
#include "racks/solstice/Solstice.h"
#include "racks/horizon/Horizon.h"
#include "racks/meridian/Meridian.h"
#include "racks/lumen/Lumen.h"
#include "racks/nebula/Nebula.h"
#include "racks/pulsar/Pulsar.h"
#include "racks/ember/Ember.h"
#include "racks/comet/Comet.h"
#include "racks/parallax/Parallax.h"
#include "racks/orbit/Orbit.h"
#include "racks/nova/Nova.h"
#include "racks/gemini/Gemini.h"
#include "racks/vulcan/Vulcan.h"
#include "racks/umbra/Umbra.h"
#include "racks/nimbus/Nimbus.h"
#include "racks/lyra/Lyra.h"
#include "racks/vega/Vega.h"
#include "racks/quasar/Quasar.h"
#include "racks/sirius/Sirius.h"
#include "core/Svf.h"
#include <juce_core/juce_core.h>
#if RS_WITH_NAM
 #include "NAM/dsp.h"
 #include "NAM/get_dsp.h"
#endif
#include <filesystem>
#include <random>
#include <set>

using namespace rs;

namespace
{
/** Parametros propios para probar un equipo fuera del host. */
struct Params
{
    std::array<std::atomic<float>, SpecRegistry::maxParamsPerRack> v;
    ParamBlock block;
    explicit Params (const RackSpec& s)
    {
        block.spec = &s;
        for (size_t i = 0; i < (size_t) SpecRegistry::maxParamsPerRack; ++i)
        {
            v[i] = i < s.params.size() ? s.params[i].def : 0.0f;
            block.ptr[i] = i < s.params.size() ? &v[i] : nullptr;
        }
    }
    void set (const RackSpec& s, const char* id, float pos) { jassert (s.indexOf (id) >= 0); v[(size_t) s.indexOf (id)] = pos; }
    /** En unidades reales (o indice de opcion / booleano). */
    void setValue (const RackSpec& s, const char* id, double value)
    {
        const auto& ps = s.params[(size_t) s.indexOf (id)];
        set (s, id, ps.kind == ParamKind::knob ? ps.toPosition (value) : ps.kind == ParamKind::sel ? ps.positionForIndex ((int) value) : (value != 0 ? 1.0f : 0.0f));
    }
};

double rms (const float* x, int n) { double a = 0; for (int i = 0; i < n; ++i) a += (double) x[i] * x[i]; return std::sqrt (a / n); }
bool allFinite (const juce::AudioBuffer<float>& b, int n, float limit = 1.0e5f)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < n; ++i) if (! std::isfinite (b.getSample (c, i)) || std::abs (b.getSample (c, i)) > limit) return false;
    return true;
}
}

//==============================================================================
struct TaperTests : juce::UnitTest
{
    TaperTests() : juce::UnitTest ("Tapers", "RackSuite") {}
    void runTest() override
    {
        const auto& reg = SpecRegistry::get();
        beginTest ("Todos los equipos cargan desde racks.json");
        expectEquals ((int) reg.racks().size(), 27);   // 12 del diseno + 15 agregados
        for (auto& r : reg.racks())
        {
            expect (r.params.size() <= (size_t) SpecRegistry::maxParamsPerRack, r.key);
            expect (r.indexOf ("power") >= 0, r.key + " sin power");
        }

        beginTest ("Las marcas impresas caen en 0/.25/.5/.75/1 y la ida y vuelta es estable");
        auto check = [this] (const RackSpec& r)
        {
            for (auto& p : r.params)
            {
                if (p.kind != ParamKind::knob || p.law == Law::step) continue;
                for (int k = 0; k < 5; ++k)
                {
                    if (std::isnan (p.scale[(size_t) k])) continue;
                    const float pos = (float) k / 4.0f;
                    if (p.isOffAt (pos)) continue;
                    const double v = p.toValue (pos);
                    expectWithinAbsoluteError (v, p.scale[(size_t) k], std::abs (p.scale[(size_t) k]) * 0.01 + 1e-6, r.key + "." + p.id + " marca " + juce::String (k));
                }
                for (float pos = 0.0f; pos <= 1.0f; pos += 0.05f)
                {
                    if (p.isOffAt (pos)) continue;
                    const float back = p.toPosition (p.toValue (pos));
                    expectWithinAbsoluteError (back, pos, 0.002f, r.key + "." + p.id + " ida y vuelta en " + juce::String (pos));
                }
            }
        };
        for (auto& r : reg.racks()) check (r);
        check (reg.prism());
        check (reg.equinox());

        beginTest ("Valores por defecto del diseno");
        const auto& h = reg.rack (RackType::horizon);
        expectWithinAbsoluteError (h.find ("hpf")->toValue (h.find ("hpf")->def), 24.0, 0.5);
        const auto& s = reg.rack (RackType::solstice);
        expect (s.find ("threshold") != nullptr);
        const auto& c = reg.rack (RackType::corona);
        expectWithinAbsoluteError (c.find ("decay")->toValue (c.find ("decay")->def), 1.25, 0.02);   // §7.4: ~1.25 s
    }
};
static TaperTests taperTests;

//==============================================================================
struct PrismTests : juce::UnitTest
{
    PrismTests() : juce::UnitTest ("Prism", "RackSuite") {}
    void runTest() override
    {
        const auto& spec = SpecRegistry::get().prism();
        const double fs = 48000;
        for (int slope = 0; slope < 3; ++slope)
        {
            beginTest ("BANDA: A + B es plano (pendiente " + spec.params[3].options[slope] + ")");
            for (double f : { 50.0, 200.0, 800.0, 3000.0, 12000.0 })
            {
                Params p (spec);
                p.set (spec, "mode", spec.params[0].positionForIndex (1));
                p.set (spec, "slope", spec.params[3].positionForIndex (slope));
                p.set (spec, "send_a", spec.params[5].toPosition (0.0));
                p.set (spec, "send_b", spec.params[6].toPosition (0.0));
                PrismProcessor prism; prism.bindParams (p.block); prism.prepare (fs, 4800, 2);
                const int n = 4800 * 4;
                juce::AudioBuffer<float> in (2, 4800), a (2, 4800), b (2, 4800);
                std::vector<float> sum;
                double phase = 0;
                for (int blk = 0; blk < n / 4800; ++blk)
                {
                    for (int i = 0; i < 4800; ++i) { const float x = 0.5f * (float) std::sin (phase); phase += 2 * juce::MathConstants<double>::pi * f / fs; in.setSample (0, i, x); in.setSample (1, i, x); }
                    prism.split (in, a, b, 4800);
                    if (blk == n / 4800 - 1)
                        for (int i = 0; i < 4800; ++i) sum.push_back (a.getSample (0, i) + b.getSample (0, i));
                }
                const double db = 20 * std::log10 (rms (sum.data(), (int) sum.size()) / (0.5 / std::sqrt (2.0)));
                expectWithinAbsoluteError (db, 0.0, 0.1, "f = " + juce::String (f));
            }
        }

        beginTest ("FULL con envios a 0 dB copia la senal");
        {
            Params p (spec);
            p.set (spec, "send_a", spec.params[5].toPosition (0.0));
            p.set (spec, "send_b", spec.params[6].toPosition (0.0));
            PrismProcessor prism; prism.bindParams (p.block); prism.prepare (fs, 512, 2);
            juce::AudioBuffer<float> in (2, 512), a (2, 512), b (2, 512);
            for (int k = 0; k < 20; ++k)
            {
                for (int i = 0; i < 512; ++i) { in.setSample (0, i, 0.3f); in.setSample (1, i, -0.3f); }
                prism.split (in, a, b, 512);
            }
            expectWithinAbsoluteError (a.getSample (0, 500), 0.3f, 1e-3f);
            expectWithinAbsoluteError (b.getSample (1, 500), -0.3f, 1e-3f);
        }

        beginTest ("Equinox: balance al centro = unidad en ambos caminos");
        {
            const auto& es = SpecRegistry::get().equinox();
            Params p (es);
            p.set (es, "balance", 0.5f);
            p.set (es, "level_a", es.find ("level_a")->toPosition (0.0));
            p.set (es, "level_b", es.find ("level_b")->toPosition (0.0));
            float ga = 0, gb = 0;
            EquinoxProcessor::pathGains (p.block, ga, gb);
            expectWithinAbsoluteError (ga, 1.0f, 0.01f);
            expectWithinAbsoluteError (gb, 1.0f, 0.01f);
        }
    }
};
static PrismTests prismTests;

//==============================================================================
struct DynamicsTests : juce::UnitTest
{
    DynamicsTests() : juce::UnitTest ("Dinamica y analisis", "RackSuite") {}
    void runTest() override
    {
        beginTest ("Solstice: curva estatica con rodilla de 6 dB");
        expectWithinAbsoluteError (SolsticeProcessor::staticGainReduction (-40.0f, -20.0f, 4.0f), 0.0f, 1e-4f);
        expectWithinAbsoluteError (SolsticeProcessor::staticGainReduction (0.0f, -20.0f, 4.0f), 15.0f, 0.01f);
        expectWithinAbsoluteError (SolsticeProcessor::staticGainReduction (-10.0f, -20.0f, 2.0f), 5.0f, 0.01f);
        const float knee = SolsticeProcessor::staticGainReduction (-20.0f, -20.0f, 4.0f);
        expect (knee > 0.0f && knee < 1.0f, "en el umbral la rodilla reduce un poco");

        beginTest ("Horizon plano con ganancias a 0 dB");
        {
            const auto& s = SpecRegistry::get().rack (RackType::horizon);
            Params p (s);
            for (auto* id : { "low_gain", "lomid_gain", "himid_gain", "high_gain", "output" }) p.set (s, id, s.find (id)->toPosition (0.0));
            p.set (s, "hpf", 0.0f); p.set (s, "lpf", 1.0f);
            HorizonProcessor h; h.bindParams (p.block); h.prepare (48000, 512, 2);
            for (double f : { 100.0, 1000.0, 10000.0 }) expectWithinAbsoluteError (h.magnitudeDb (f), 0.0, 0.2, juce::String (f));
        }

        beginTest ("Meridian detecta 440 Hz");
        {
            const double rate = 12000;
            std::vector<float> x (2048), scratch;
            for (int i = 0; i < 2048; ++i) x[(size_t) i] = (float) std::sin (2 * juce::MathConstants<double>::pi * 440.0 * i / rate);
            const float f = MeridianProcessor::detectPitch (x.data(), 2048, rate, 30.0f, 1500.0f, scratch);
            expectWithinAbsoluteError (f, 440.0f, 0.5f);
        }

        beginTest ("Lumen: seno de 1 kHz a -20 dBFS en estereo = -20 LUFS (momentaneo)");
        {
            const auto& s = SpecRegistry::get().rack (RackType::lumen);
            Params p (s);
            LumenProcessor l; l.bindParams (p.block); l.prepare (48000, 480, 2);
            juce::AudioBuffer<float> b (2, 480);
            const float amp = (float) std::pow (10.0, -20.0 / 20.0);
            double ph = 0;
            ProcessContext ctx;
            for (int k = 0; k < 300; ++k)
            {
                for (int i = 0; i < 480; ++i) { const float v = amp * (float) std::sin (ph); ph += 2 * juce::MathConstants<double>::pi * 1000.0 / 48000.0; b.setSample (0, i, v); b.setSample (1, i, v); }
                l.process (b, 480, ctx);
                if (k % 10 == 0) l.updateAnalysis();
            }
            l.updateAnalysis();
            MeterFrame m; l.getMeters (m);
            expectWithinAbsoluteError (m.extra[0], -20.0f, 0.3f, "momentaneo");
            expectWithinAbsoluteError (m.extra[2], -20.0f, 0.3f, "integrado");
        }
    }
};
static DynamicsTests dynamicsTests;

//==============================================================================
struct RobustnessTests : juce::UnitTest
{
    RobustnessTests() : juce::UnitTest ("Robustez", "RackSuite") {}
    void runTest() override
    {
        std::mt19937 rng (1234);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        for (auto& spec : SpecRegistry::get().racks())
        {
            beginTest ("Sin NaN/Inf ni explosiones: " + spec.name);
            for (int trial = 0; trial < 6; ++trial)
            {
                Params p (spec);
                for (size_t i = 0; i < spec.params.size(); ++i)
                    if (spec.params[i].id != "power")
                        p.v[i] = trial == 0 ? 0.0f : trial == 1 ? 1.0f : u (rng);
                for (double fs : { 44100.0, 96000.0 })
                {
                    auto rack = createRack (spec.rackType);
                    rack->bindParams (p.block);
                    rack->prepare (fs, 256, 2);
                    juce::AudioBuffer<float> b (2, 256), sc (2, 256);
                    ProcessContext ctx; ctx.sidechain = &sc; ctx.bpm = 120;
                    bool ok = true;
                    for (int k = 0; k < 200; ++k)
                    {
                        for (int c = 0; c < 2; ++c)
                            for (int i = 0; i < 256; ++i)
                            {
                                float x = (u (rng) * 2 - 1) * (k < 100 ? 1.0f : 0.0f);
                                if (k == 10 && i == 5) x = std::numeric_limits<float>::quiet_NaN();
                                if (k == 11 && i == 7) x = std::numeric_limits<float>::infinity();
                                if (k == 12) x *= 1000.0f;
                                b.setSample (c, i, x);
                                sc.setSample (c, i, x);
                            }
                        const int n = (k % 3 == 0) ? 1 + (k % 255) : 256;   // bloques de tamano variable
                        rack->process (b, n, ctx);
                        if (k % 20 == 0) rack->updateAnalysis();
                        // Pulsar con todo al maximo apila 8 bandas de +30 dB (mas la dinamica): ganancia
                        // enorme pero legitima; ahi solo se exige que siga siendo finito
                        if (k > 14 && ! allFinite (b, n, spec.rackType == RackType::pulsar ? 1.0e30f : 1.0e5f)) ok = false;
                    }
                    expect (ok, spec.name + " intento " + juce::String (trial) + " a " + juce::String (fs));
                    MeterFrame m; rack->getMeters (m);
                    for (float e : m.extra) expect (std::isfinite (e), spec.name + " medidor no finito");
                }
            }
        }
    }
};
static RobustnessTests robustnessTests;

//==============================================================================
struct ChainTests : juce::UnitTest
{
    ChainTests() : juce::UnitTest ("Reglas de la cadena", "RackSuite") {}
    void runTest() override
    {
        beginTest ("Insercion despues del seleccionado / sin seleccion / nodos");
        ChainModel m;
        expect (! m.sel.has_value());
        auto* s1 = m.insertFromLibrary (RackType::solstice);   // sin seleccion -> final de SALIDA
        expect (s1 != nullptr && m.locate (s1->id)->first == Seg::post);
        m.select (Selection { Seg::post, 0 });
        auto id2 = m.insertFromLibrary (RackType::zenith)->id;
        expect (m.locate (id2)->second == 1);
        m.setSplit (true);
        m.select (Selection { Seg::split, 0 });
        auto id3 = m.insertFromLibrary (RackType::corona)->id;
        expect (m.locate (id3)->first == Seg::a && m.locate (id3)->second == 0, "SPLIT -> inicio de A");
        m.select (Selection { Seg::mix, 0 });
        auto id4 = m.insertFromLibrary (RackType::halo)->id;
        expect (m.locate (id4)->first == Seg::post && m.locate (id4)->second == 0, "MIX -> inicio de SALIDA");

        beginTest ("Quitar selecciona el anterior del mismo segmento");
        m.select (Selection { Seg::post, 2 });
        const auto removed = m.seg (Seg::post)[2].id;
        m.remove (removed);
        expect (m.sel->seg == Seg::post && m.sel->index == 1);

        beginTest ("Split apagado: nodos -> ENTRADA 1, B oculto no cuenta");
        m.select (Selection { Seg::pre, 0 });   // pre vacio -> primero existente
        expect (m.sel->seg == Seg::a);
        m.insertAt (RackType::aurora, Seg::b, 0);
        const int withSplit = m.countInChain();
        m.setSplit (false);
        expectEquals (m.countInChain(), withSplit - 1);
        m.select (Selection { Seg::b, 0 });
        expect (m.sel->seg != Seg::b, "B no es seleccionable sin split");
        m.insertAt (RackType::eclipse, Seg::pre, 0);
        m.setSplit (true); m.select (Selection { Seg::mix, 0 }); m.setSplit (false);
        expect (m.sel->seg == Seg::pre && m.sel->index == 0);

        beginTest ("Limites: 8 por camino, 16 en total, pool unico");
        ChainModel l;
        for (int i = 0; i < 10; ++i) l.insertAt (RackType::halo, Seg::a, 0);
        expectEquals ((int) l.seg (Seg::a).size(), 8);
        for (int i = 0; i < 10; ++i) l.insertAt (RackType::halo, Seg::post, 0);
        expectEquals (l.totalRacks(), 16);
        expect (l.atLimit());
        std::set<int> pools;
        for (auto& s : l.segs) for (auto& x : s) pools.insert (x.pool);
        expectEquals ((int) pools.size(), 16);

        beginTest ("Mover conserva la ranura del pool");
        ChainModel mv;
        auto a = mv.insertAt (RackType::corona, Seg::pre, 0)->id;
        mv.insertAt (RackType::halo, Seg::pre, 1);
        const int pool = mv.find (a)->pool;
        mv.move (a, Seg::post, 0);
        expect (mv.find (a)->pool == pool && mv.locate (a)->first == Seg::post);
        mv.move (a, Seg::post, 0);
        expectEquals (mv.locate (a)->second, 0);
    }
};
static ChainTests chainTests;

//==============================================================================
namespace
{
/** Ganancia en dB de un equipo para un seno de frecuencia f (estereo o con L/R distintos). */
double sineGainDb (RackProcessor& r, double fs, double f, float ampL, float ampR, int channel = 0)
{
    r.prepare (fs, 512, 2);
    juce::AudioBuffer<float> b (2, 512);
    ProcessContext ctx;
    double in = 0, out = 0; long ph = 0;
    for (int k = 0; k < 400; ++k)
    {
        for (int i = 0; i < 512; ++i, ++ph)
        {
            const float x = (float) std::sin (2.0 * juce::MathConstants<double>::pi * f * (double) ph / fs);
            b.setSample (0, i, x * ampL); b.setSample (1, i, x * ampR);
        }
        const double inR = rms (b.getReadPointer (channel), 512);
        r.process (b, 512, ctx);
        if (k >= 300) { in += inR; out += rms (b.getReadPointer (channel), 512); }
    }
    return 20.0 * std::log10 (out / juce::jmax (1.0e-12, in));
}
}

struct TouchRackTests : juce::UnitTest
{
    TouchRackTests() : juce::UnitTest ("Nebula y Pulsar", "RackSuite") {}
    void runTest() override
    {
        const auto& neb = SpecRegistry::get().rack (RackType::nebula);
        const auto& pul = SpecRegistry::get().rack (RackType::pulsar);

        beginTest ("Orden de parametros = enums de C++");
        expectEquals (neb.indexOf ("b1_thresh"), NebulaProcessor::bandParam (0, NebulaProcessor::bThresh));
        expectEquals (neb.indexOf ("b4_on"), NebulaProcessor::bandParam (3, NebulaProcessor::bOn));
        expectEquals (neb.indexOf ("d1_on"), NebulaProcessor::dynParam (0, NebulaProcessor::dOn));
        expectEquals (neb.indexOf ("d2_solo"), NebulaProcessor::dynParam (1, NebulaProcessor::dSolo));
        expectEquals (neb.indexOf ("ratio"), (int) NebulaProcessor::ratio);
        expectEquals (neb.indexOf ("power"), (int) NebulaProcessor::power);
        expectEquals (neb.indexOf ("xover3"), (int) NebulaProcessor::xover3);
        expectEquals (pul.indexOf ("e1_on"), PulsarProcessor::bandParam (0, PulsarProcessor::fOn));
        expectEquals (pul.indexOf ("e8_thresh"), PulsarProcessor::bandParam (7, PulsarProcessor::fThresh));
        expectEquals (pul.indexOf ("output"), (int) PulsarProcessor::output);
        expectEquals (pul.indexOf ("power"), (int) PulsarProcessor::power);
        expect ((int) pul.params.size() <= SpecRegistry::maxParamsPerRack);

        beginTest ("Nebula: sin accion la suma de bandas es plana (+-0.2 dB)");
        for (double f : { 40.0, 120.0, 500.0, 1000.0, 4000.0, 5000.0, 12000.0 })
        {
            Params p (neb);
            for (int b = 1; b <= 4; ++b) p.setValue (neb, ("b" + juce::String (b) + "_range").toRawUTF8(), 0.0);
            NebulaProcessor r; r.bindParams (p.block);
            const double g = sineGainDb (r, 48000, f, 0.5f, 0.5f);
            expect (std::abs (g) < 0.2, juce::String (f) + " Hz: " + juce::String (g, 3) + " dB");
        }

        beginTest ("Nebula: la banda grave comprime hasta RANGE y no toca los agudos");
        {
            Params p (neb);
            for (int b = 2; b <= 4; ++b) p.setValue (neb, ("b" + juce::String (b) + "_range").toRawUTF8(), 0.0);
            p.setValue (neb, "b1_thresh", -40); p.setValue (neb, "b1_range", -6); p.setValue (neb, "ratio", 4);
            NebulaProcessor r; r.bindParams (p.block);
            const double low = sineGainDb (r, 48000, 60, 0.5f, 0.5f);
            expect (std::abs (low + 6.0) < 0.5, "60 Hz: " + juce::String (low, 2) + " dB (se esperaban -6)");
            NebulaProcessor r2; r2.bindParams (p.block);
            const double high = sineGainDb (r2, 48000, 8000, 0.5f, 0.5f);
            expect (std::abs (high) < 0.3, "8 kHz: " + juce::String (high, 2) + " dB");
        }

        beginTest ("Nebula: banda dinamica flotante");
        {
            Params p (neb);
            for (int b = 1; b <= 4; ++b) p.setValue (neb, ("b" + juce::String (b) + "_range").toRawUTF8(), 0.0);
            p.setValue (neb, "d1_on", 1); p.setValue (neb, "d1_freq", 3000); p.setValue (neb, "d1_q", 1.5);
            p.setValue (neb, "d1_thresh", -40); p.setValue (neb, "d1_range", -8);
            NebulaProcessor r; r.bindParams (p.block);
            const double at = sineGainDb (r, 48000, 3000, 0.5f, 0.5f);
            expect (std::abs (at + 8.0) < 0.6, "3 kHz: " + juce::String (at, 2) + " dB (se esperaban -8)");
            NebulaProcessor r2; r2.bindParams (p.block);
            const double away = sineGainDb (r2, 48000, 150, 0.5f, 0.5f);
            expect (std::abs (away) < 0.5, "150 Hz: " + juce::String (away, 2) + " dB");
        }

        auto band = [&] (Params& p, int b, int type, double f, double gain, double q)
        {
            const auto pre = "e" + juce::String (b) + "_";
            p.setValue (pul, (pre + "on").toRawUTF8(), 1); p.setValue (pul, (pre + "type").toRawUTF8(), type);
            p.setValue (pul, (pre + "freq").toRawUTF8(), f); p.setValue (pul, (pre + "gain").toRawUTF8(), gain);
            p.setValue (pul, (pre + "q").toRawUTF8(), q);
        };

        beginTest ("Pulsar: sin bandas es transparente");
        {
            Params p (pul);
            PulsarProcessor r; r.bindParams (p.block);
            expect (std::abs (sineGainDb (r, 48000, 1000, 0.5f, 0.5f)) < 0.01);
        }
        beginTest ("Pulsar: campana +6 dB en 1 kHz");
        {
            Params p (pul); band (p, 1, PulsarProcessor::bell, 1000, 6, 1);
            PulsarProcessor r; r.bindParams (p.block);
            const double at = sineGainDb (r, 48000, 1000, 0.3f, 0.3f);
            expect (std::abs (at - 6.0) < 0.15, "1 kHz: " + juce::String (at, 3));
            PulsarProcessor r2; r2.bindParams (p.block);
            const double far = sineGainDb (r2, 48000, 60, 0.3f, 0.3f);
            expect (std::abs (far) < 0.3, "60 Hz: " + juce::String (far, 3));
        }
        beginTest ("Pulsar: corte de graves 24 dB/oct");
        {
            Params p (pul); band (p, 1, PulsarProcessor::lowCut, 100, 0, 1);
            p.setValue (pul, "e1_slope", 2);
            PulsarProcessor r; r.bindParams (p.block);
            const double fc = sineGainDb (r, 48000, 100, 0.3f, 0.3f);
            expect (std::abs (fc + 3.01) < 0.2, "100 Hz (Butterworth: -3 dB en el corte): " + juce::String (fc, 2));
            PulsarProcessor r2; r2.bindParams (p.block);
            const double oct = sineGainDb (r2, 48000, 50, 0.3f, 0.3f);
            expect (oct < -20.0, "50 Hz: " + juce::String (oct, 2));
            PulsarProcessor r3; r3.bindParams (p.block);
            expect (std::abs (sineGainDb (r3, 48000, 2000, 0.3f, 0.3f)) < 0.1);
        }
        beginTest ("Pulsar: dinamica baja la banda hasta RANGE");
        {
            Params p (pul); band (p, 1, PulsarProcessor::bell, 2000, 0, 1);
            p.setValue (pul, "e1_range", -6); p.setValue (pul, "e1_thresh", -40);
            PulsarProcessor r; r.bindParams (p.block);
            const double loud = sineGainDb (r, 48000, 2000, 0.5f, 0.5f);
            expect (std::abs (loud + 6.0) < 0.4, "fuerte: " + juce::String (loud, 2));
            PulsarProcessor r2; r2.bindParams (p.block);
            const double quiet = sineGainDb (r2, 48000, 2000, 0.0005f, 0.0005f);
            expect (std::abs (quiet) < 0.3, "suave: " + juce::String (quiet, 2));
        }
        beginTest ("Pulsar: SIDE no toca una senal mono");
        {
            Params p (pul); band (p, 1, PulsarProcessor::bell, 1000, 12, 1);
            p.setValue (pul, "e1_place", PulsarProcessor::side);
            PulsarProcessor r; r.bindParams (p.block);
            expect (std::abs (sineGainDb (r, 48000, 1000, 0.3f, 0.3f)) < 0.01);
            PulsarProcessor r2; r2.bindParams (p.block);   // con L = -R (solo side) si actua
            expect (std::abs (sineGainDb (r2, 48000, 1000, 0.3f, -0.3f) - 12.0) < 0.2);
        }
    }
};
static TouchRackTests touchRackTests;

#if RS_WITH_NAM
//==============================================================================
// Los modelos de ejemplo de NeuralAmpModelerCore deben cargarse: comprueba que las arquitecturas
// (WaveNet, LSTM, ConvNet...) quedan registradas en el binario y no las descarta el enlazador.
struct NamLoadTests : juce::UnitTest
{
    NamLoadTests() : juce::UnitTest ("NAM", "Rack Suite") {}
    void runTest() override
    {
        beginTest ("modelos de ejemplo");
        const juce::File dir (RS_NAM_EXAMPLES);
        for (auto name : { "wavenet.nam", "lstm.nam", "wavenet_a1_standard.nam", "A2.nam" })
        {
            const auto f = dir.getChildFile (name);
            if (! f.existsAsFile()) { logMessage (juce::String ("falta ") + name); continue; }
            juce::String err;
            std::unique_ptr<nam::DSP> dsp;
            try { dsp = nam::get_dsp (std::filesystem::path (f.getFullPathName().toWideCharPointer())); }
            catch (const std::exception& e) { err = e.what(); }
            expect (dsp != nullptr, juce::String (name) + ": " + err);
            if (dsp == nullptr) continue;
            dsp->Reset (48000.0, 256);
            std::vector<NAM_SAMPLE> in (256), out (256);
            for (int i = 0; i < 256; ++i) in[(size_t) i] = (NAM_SAMPLE) (0.1 * std::sin (i * 0.05));
            NAM_SAMPLE* ip[1] = { in.data() }; NAM_SAMPLE* op[1] = { out.data() };
            dsp->process (ip, op, 256);
            bool finite = true;
            for (auto v : out) finite = finite && std::isfinite ((float) v);
            expect (finite, juce::String (name) + ": salida no finita");
        }
    }
};
static NamLoadTests namLoadTests;
#endif

//==============================================================================
struct StdoutLogger : juce::Logger
{
    void logMessage (const juce::String& m) override { std::printf ("%s\n", m.toRawUTF8()); std::fflush (stdout); }
};

int main()
{
    StdoutLogger logger;
    juce::Logger::setCurrentLogger (&logger);
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runAllTests();
    int failures = 0, passes = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        failures += runner.getResult (i)->failures;
        passes += runner.getResult (i)->passes;
    }
    std::printf ("\n%d comprobaciones, %d fallos\n%s\n", passes + failures, failures, failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED");
    juce::Logger::setCurrentLogger (nullptr);
    return failures == 0 ? 0 : 1;
}

//==============================================================================
namespace
{
/** Ganancia (dB) de un equipo para un seno en estado estable, compensando su latencia. */
double steadyGainDb (RackProcessor& r, double fs, double f, float amp, int blocks = 300)
{
    r.prepare (fs, 512, 2);
    juce::AudioBuffer<float> b (2, 512);
    ProcessContext ctx;
    double in = 0, out = 0; long ph = 0;
    for (int k = 0; k < blocks; ++k)
    {
        for (int i = 0; i < 512; ++i, ++ph)
        {
            const float x = amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * f * (double) ph / fs);
            b.setSample (0, i, x); b.setSample (1, i, x);
        }
        const double inR = rms (b.getReadPointer (0), 512);
        r.process (b, 512, ctx);
        if (k >= blocks - 100) { in += inR; out += rms (b.getReadPointer (0), 512); }
    }
    return 20.0 * std::log10 (out / juce::jmax (1.0e-12, in));
}
/** Distorsion armonica total (%) de un seno de 1 kHz despues del equipo (DFT de los armonicos 2..9). */
double thdPercent (RackProcessor& r, double fs, float amp)
{
    const int n = 48000;
    r.prepare (fs, 512, 2);
    juce::AudioBuffer<float> b (2, 512);
    ProcessContext ctx;
    std::vector<float> y;
    for (long ph = 0; (int) y.size() < 2 * n;)
    {
        for (int i = 0; i < 512; ++i, ++ph) { const float x = amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (double) ph / fs); b.setSample (0, i, x); b.setSample (1, i, x); }
        r.process (b, 512, ctx);
        for (int i = 0; i < 512; ++i) y.push_back (b.getSample (0, i));
    }
    auto amplitude = [&] (double f)
    {
        double re = 0, im = 0;
        for (int i = n; i < 2 * n; ++i) { const double w = 2.0 * juce::MathConstants<double>::pi * f * i / fs; re += y[(size_t) i] * std::cos (w); im += y[(size_t) i] * std::sin (w); }
        return std::sqrt (re * re + im * im);
    };
    double h = 0; for (int k = 2; k <= 9; ++k) { const double a = amplitude (1000.0 * k); h += a * a; }
    return 100.0 * std::sqrt (h) / amplitude (1000.0);
}
}

struct FxRackTests : juce::UnitTest
{
    FxRackTests() : juce::UnitTest ("Ember y Comet", "RackSuite") {}
    void runTest() override
    {
        const auto& em = SpecRegistry::get().rack (RackType::ember);
        const auto& co = SpecRegistry::get().rack (RackType::comet);

        beginTest ("Orden de parametros = enums de C++");
        expectEquals (em.indexOf ("drive"), (int) EmberProcessor::drive);
        expectEquals (em.indexOf ("type"), (int) EmberProcessor::type_);
        expectEquals (em.indexOf ("hiss"), (int) EmberProcessor::hiss);
        expectEquals (em.indexOf ("meter_mode"), (int) EmberProcessor::meterMode);
        expectEquals (co.indexOf ("speed"), (int) CometProcessor::speed);
        expectEquals (co.indexOf ("link"), (int) CometProcessor::link);
        expectEquals (co.indexOf ("meter_mode"), (int) CometProcessor::meterMode);

        beginTest ("Ember: a bajo nivel y sin color es transparente (los tres modos)");
        for (int mode = 0; mode < 3; ++mode)
        {
            Params p (em);
            p.setValue (em, "type", mode); p.setValue (em, "drive", 0); p.setValue (em, "bump", 0);
            p.setValue (em, "hf", 22000); p.setValue (em, "wow", 0); p.setValue (em, "flutter", 0);
            EmberProcessor r; r.bindParams (p.block);
            const double g = steadyGainDb (r, 48000, 1000, 0.01f);
            expect (std::abs (g) < 0.15, "modo " + juce::String (mode) + ": " + juce::String (g, 3) + " dB");
        }

        beginTest ("Ember: AUTO GAIN iguala el nivel a -20 dBFS con mucho DRIVE");
        for (int mode = 0; mode < 3; ++mode)
        {
            Params p (em);
            p.setValue (em, "type", mode); p.setValue (em, "drive", 18); p.setValue (em, "bump", 0);
            p.setValue (em, "hf", 22000); p.setValue (em, "wow", 0); p.setValue (em, "flutter", 0); p.setValue (em, "emph", 0);
            EmberProcessor r; r.bindParams (p.block);
            const double g = steadyGainDb (r, 48000, 1000, 0.1f * std::sqrt (2.0f));   // -20 dBFS RMS... pico 0.141
            expect (std::abs (g) < 1.5, "modo " + juce::String (mode) + ": " + juce::String (g, 2) + " dB");
        }

        beginTest ("Ember: DRIVE agrega armonicos; TUBE agrega pares");
        {
            Params p (em);
            p.setValue (em, "drive", 0); p.setValue (em, "wow", 0); p.setValue (em, "flutter", 0);
            EmberProcessor a; a.bindParams (p.block);
            const double clean = thdPercent (a, 48000, 0.05f);
            p.setValue (em, "drive", 18);
            EmberProcessor b; b.bindParams (p.block);
            const double driven = thdPercent (b, 48000, 0.3f);
            expect (clean < 0.5 && driven > 3.0, "THD limpio " + juce::String (clean, 3) + " %, con drive " + juce::String (driven, 2) + " %");
            // pares: la curva TUBE no es simetrica, TAPE si
            expect (std::abs (EmberProcessor::shape (EmberProcessor::tube, 0.5f) + EmberProcessor::shape (EmberProcessor::tube, -0.5f)) > 0.02f);
            expect (std::abs (EmberProcessor::shape (EmberProcessor::tape, 0.5f) + EmberProcessor::shape (EmberProcessor::tape, -0.5f)) < 1.0e-6f);
        }

        beginTest ("Ember: MIX 50 % no produce filtro peine (seco alineado con la latencia)");
        {
            Params p (em);
            p.setValue (em, "drive", 0); p.setValue (em, "bump", 0); p.setValue (em, "hf", 22000);
            p.setValue (em, "wow", 0); p.setValue (em, "flutter", 0); p.setValue (em, "mix", 50);
            for (double f : { 1000.0, 5000.0, 11000.0 })
            {
                EmberProcessor r; r.bindParams (p.block);
                const double g = steadyGainDb (r, 48000, f, 0.01f);
                expect (std::abs (g) < 0.3, juce::String (f) + " Hz: " + juce::String (g, 3) + " dB");
            }
            EmberProcessor r; r.bindParams (p.block); r.prepare (48000, 512, 2);
            expect (r.getLatencySamples() > 60 && r.getLatencySamples() < 120, "latencia " + juce::String (r.getLatencySamples()));
        }

        beginTest ("Comet: con ATTACK y SUSTAIN en 0 la señal pasa intacta");
        {
            Params p (co);
            CometProcessor r; r.bindParams (p.block); r.prepare (48000, 256, 2);
            juce::AudioBuffer<float> b (2, 256);
            ProcessContext ctx;
            juce::Random rnd (7);
            float maxErr = 0;
            for (int k = 0; k < 50; ++k)
            {
                for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) b.setSample (c, i, (rnd.nextFloat() * 2 - 1) * (k % 7 == 0 ? 0.9f : 0.05f));
                juce::AudioBuffer<float> ref (b);
                r.process (b, 256, ctx);
                for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) maxErr = juce::jmax (maxErr, std::abs (b.getSample (c, i) - ref.getSample (c, i)));
            }
            expect (maxErr < 1.0e-6f, juce::String (maxErr));
        }

        // golpes: seno de 200 Hz con caida exponencial cada 250 ms; se mide el pico del golpe y la cola
        auto hits = [] (CometProcessor& r, double& headDb, double& tailDb)
        {
            const double fs = 48000;
            r.prepare (fs, 480, 2);
            juce::AudioBuffer<float> b (2, 480);
            ProcessContext ctx;
            double head = 0, tail = 0, headIn = 0, tailIn = 0;
            long t = 0;
            for (int k = 0; k < 400; ++k)
            {
                juce::AudioBuffer<float> in (2, 480);
                for (int i = 0; i < 480; ++i, ++t)
                {
                    const long ph = t % 12000;
                    const float x = 0.5f * (float) (std::exp (-ph / (0.06 * fs)) * std::sin (2.0 * juce::MathConstants<double>::pi * 200.0 * ph / fs));
                    b.setSample (0, i, x); b.setSample (1, i, x); in.setSample (0, i, x);
                }
                r.process (b, 480, ctx);
                if (k < 100) continue;
                const long ph0 = (t - 480) % 12000;
                const double ri = rms (in.getReadPointer (0), 480), ro = rms (b.getReadPointer (0), 480);
                if (ph0 < 480) { headIn += ri; head += ro; }                            // los primeros 10 ms
                else if (ph0 >= 4800 && ph0 < 9600) { tailIn += ri; tail += ro; }     // de 100 a 200 ms
            }
            headDb = 20.0 * std::log10 (head / headIn);
            tailDb = 20.0 * std::log10 (tail / tailIn);
        };

        beginTest ("Comet: ATTACK realza el golpe y no la cola");
        {
            Params p (co); p.setValue (co, "attack", 100);
            CometProcessor r; r.bindParams (p.block);
            double h, t; hits (r, h, t);
            expect (h > 2.0 && std::abs (t) < 1.0, "golpe " + juce::String (h, 2) + " dB, cola " + juce::String (t, 2) + " dB");
        }
        beginTest ("Comet: SUSTAIN negativo acorta la cola y deja el golpe");
        {
            Params p (co); p.setValue (co, "sustain", -100);
            CometProcessor r; r.bindParams (p.block);
            double h, t; hits (r, h, t);
            expect (t < -4.0 && h > -1.5, "golpe " + juce::String (h, 2) + " dB, cola " + juce::String (t, 2) + " dB");
        }
        beginTest ("Comet: CLIP nunca pasa de 0 dBFS");
        {
            expect (std::abs (CometProcessor::softClip (10.0f)) <= 1.0f);
            expect (std::abs (CometProcessor::softClip (0.5f) - 0.5f) < 1.0e-7f);
            expect (CometProcessor::softClip (-3.0f) >= -1.0f);
        }
    }
};
static FxRackTests fxRackTests;

//==============================================================================
namespace
{
/** Pasa un estereo generado por gen(muestra, L, R) y devuelve RMS de entrada/salida por canal y de la
    suma mono, en los ultimos 'measure' bloques de 512. */
struct StereoRun { double inL = 0, inR = 0, outL = 0, outR = 0, inSum = 0, outSum = 0, outDiff = 0; };
template <typename Gen>
StereoRun runStereo (RackProcessor& r, double fs, Gen gen, int blocks = 200, int measure = 80, ProcessContext ctx = {})
{
    r.prepare (fs, 512, 2);
    juce::AudioBuffer<float> b (2, 512);
    StereoRun s; long ph = 0; int cnt = 0;
    std::vector<float> sumIn (512);
    for (int k = 0; k < blocks; ++k)
    {
        for (int i = 0; i < 512; ++i, ++ph) { float l, rr; gen (ph, l, rr); b.setSample (0, i, l); b.setSample (1, i, rr); sumIn[(size_t) i] = l + rr; }
        const double iL = rms (b.getReadPointer (0), 512), iR = rms (b.getReadPointer (1), 512), iS = rms (sumIn.data(), 512);
        r.process (b, 512, ctx);
        ctx.ppqPosition += 512.0 / fs * ctx.bpm / 60.0;
        if (k >= blocks - measure)
        {
            double sum = 0, diff = 0;
            for (int i = 0; i < 512; ++i) { const double l = b.getSample (0, i), rr = b.getSample (1, i); sum += (l + rr) * (l + rr); diff += (l - rr) * (l - rr); }
            s.inL += iL; s.inR += iR; s.inSum += iS;
            s.outL += rms (b.getReadPointer (0), 512); s.outR += rms (b.getReadPointer (1), 512);
            s.outSum += std::sqrt (sum / 512); s.outDiff += std::sqrt (diff / 512); ++cnt;
        }
    }
    for (auto* v : { &s.inL, &s.inR, &s.outL, &s.outR, &s.inSum, &s.outSum, &s.outDiff }) *v /= cnt;
    return s;
}
double db (double a, double b) { return 20.0 * std::log10 (juce::jmax (1.0e-12, a) / juce::jmax (1.0e-12, b)); }
auto sine (double f, double fs, float amp, double phase = 0.0)
{
    return [=] (long n) { return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * f * (double) n / fs + phase); };
}
}

struct ImageModRackTests : juce::UnitTest
{
    ImageModRackTests() : juce::UnitTest ("Parallax y Orbit", "RackSuite") {}
    void runTest() override
    {
        const auto& px = SpecRegistry::get().rack (RackType::parallax);
        const auto& ob = SpecRegistry::get().rack (RackType::orbit);
        const double fs = 48000;

        beginTest ("Orden de parametros = enums de C++");
        expectEquals (px.indexOf ("x3"), (int) ParallaxProcessor::x3);
        expectEquals (px.indexOf ("meter"), (int) ParallaxProcessor::meter);
        expectEquals (px.indexOf ("side"), (int) ParallaxProcessor::side);
        expectEquals (px.indexOf ("meter_mode"), (int) ParallaxProcessor::meterMode);
        expectEquals (ob.indexOf ("output"), (int) OrbitProcessor::output);
        expectEquals (ob.indexOf ("type"), (int) OrbitProcessor::type_);
        expectEquals (ob.indexOf ("wet"), (int) OrbitProcessor::wet);
        expectEquals (ob.indexOf ("meter_mode"), (int) OrbitProcessor::meterMode);

        beginTest ("Parallax: en sus valores por defecto no cambia el nivel de ningun canal");
        for (double f : { 60.0, 300.0, 1000.0, 5000.0, 12000.0 })
        {
            Params p (px); ParallaxProcessor r; r.bindParams (p.block);
            auto sl = sine (f, fs, 0.4f), sr = sine (f, fs, 0.15f, 1.0);
            const auto s = runStereo (r, fs, [&] (long n, float& l, float& rr) { l = sl (n); rr = sr (n); });
            expect (std::abs (db (s.outL, s.inL)) < 0.1 && std::abs (db (s.outR, s.inR)) < 0.1,
                    juce::String (f) + " Hz: L " + juce::String (db (s.outL, s.inL), 3) + " R " + juce::String (db (s.outR, s.inR), 3));
        }

        beginTest ("Parallax: WIDTH y SPACE no cambian la suma mono");
        for (double f : { 100.0, 700.0, 3000.0, 9000.0 })
        {
            auto sl = sine (f, fs, 0.4f), sr = sine (f, fs, 0.25f, 0.7);
            auto gen = [&] (long n, float& l, float& rr) { l = sl (n); rr = sr (n); };
            Params p0 (px); ParallaxProcessor r0; r0.bindParams (p0.block);
            const auto ref = runStereo (r0, fs, gen);
            Params p (px);
            p.setValue (px, "width_lo", 0); p.setValue (px, "width_lm", 200); p.setValue (px, "width_hm", 40); p.setValue (px, "width_hi", 170);
            p.setValue (px, "space", 100);
            ParallaxProcessor r; r.bindParams (p.block);
            const auto s = runStereo (r, fs, gen);
            expect (std::abs (db (s.outSum, ref.outSum)) < 0.05, juce::String (f) + " Hz: " + juce::String (db (s.outSum, ref.outSum), 3) + " dB");
        }

        beginTest ("Parallax: WIDTH 0 da mono y 200 duplica el lado");
        {
            auto sl = sine (1000.0, fs, 0.4f), sr = sine (1000.0, fs, 0.1f, 2.0);
            Params p (px);
            for (auto* id : { "width_lo", "width_lm", "width_hm", "width_hi" }) p.setValue (px, id, 0);
            ParallaxProcessor r; r.bindParams (p.block);
            const auto s = runStereo (r, fs, [&] (long n, float& l, float& rr) { l = sl (n); rr = sr (n); });
            expect (s.outDiff < 1.0e-4 * s.outSum, "L-R residual " + juce::String (s.outDiff));
            expect (r.correlation() > 0.999f, "correlacion " + juce::String (r.correlation()));

            Params p2 (px);
            for (auto* id : { "width_lo", "width_lm", "width_hm", "width_hi" }) p2.setValue (px, id, 200);
            ParallaxProcessor r2; r2.bindParams (p2.block);
            auto ss = sine (1000.0, fs, 0.2f);
            const auto s2 = runStereo (r2, fs, [&] (long n, float& l, float& rr) { l = ss (n); rr = -ss (n); });
            expect (std::abs (db (s2.outL, s2.inL) - 6.02) < 0.1, "lado x2: " + juce::String (db (s2.outL, s2.inL), 3) + " dB");
            expect (r2.correlation() < -0.999f, "correlacion " + juce::String (r2.correlation()));
        }

        beginTest ("Parallax: MONO BASS quita el lado debajo del corte y deja el resto");
        {
            Params p (px); p.setValue (px, "mono_bass", 120);
            for (double f : { 30.0, 2000.0 })
            {
                ParallaxProcessor r; r.bindParams (p.block);
                auto ss = sine (f, fs, 0.3f);
                const auto s = runStereo (r, fs, [&] (long n, float& l, float& rr) { l = ss (n); rr = -ss (n); });
                const double g = db (s.outL, s.inL);
                expect (f < 100 ? g < -20.0 : std::abs (g) < 0.1, juce::String (f) + " Hz lado: " + juce::String (g, 2) + " dB");
            }
        }

        beginTest ("Parallax: SOLO de una banda y SIDE");
        {
            Params p (px); p.setValue (px, "solo_lo", 1);
            for (double f : { 40.0, 6000.0 })
            {
                ParallaxProcessor r; r.bindParams (p.block);
                auto sm = sine (f, fs, 0.3f);
                const auto s = runStereo (r, fs, [&] (long n, float& l, float& rr) { l = rr = sm (n); });
                const double g = db (s.outL, s.inL);
                expect (f < 100 ? std::abs (g) < 0.3 : g < -40.0, juce::String (f) + " Hz con SOLO LOW: " + juce::String (g, 2) + " dB");
            }
            Params ps (px); ps.setValue (px, "side", 1);
            ParallaxProcessor r; r.bindParams (ps.block);
            auto sm = sine (1000.0, fs, 0.3f);
            const auto s = runStereo (r, fs, [&] (long n, float& l, float& rr) { l = rr = sm (n); });   // todo medio
            expect (db (s.outL, s.inL) < -60.0, "SIDE con senal mono: " + juce::String (db (s.outL, s.inL), 1) + " dB");
        }

        beginTest ("Orbit: forma del LFO y divisiones de SYNC");
        for (int k = 0; k <= 20; ++k)
            for (int j = 0; j < 200; ++j)
            {
                const float v = OrbitProcessor::lfoShape (j / 200.0, k / 20.0f);
                expect (v >= -1.0001f && v <= 1.0001f);
            }
        expect (std::abs (OrbitProcessor::lfoShape (0.1, 0.0f) - (float) std::sin (0.2 * juce::MathConstants<double>::pi)) < 1.0e-6f);
        expect (std::abs (OrbitProcessor::lfoShape (0.25, 0.5f) - 1.0f) < 1.0e-5f);
        expect (std::abs (OrbitProcessor::lfoShape (0.125, 0.5f) - 0.5f) < 1.0e-4f);   // triangulo: rampa lineal
        expect (OrbitProcessor::lfoShape (0.05, 1.0f) > 0.9f);                           // cuadrada: sube enseguida
        expectEquals (OrbitProcessor::syncBeats (0.0f), 8.0);
        expectEquals (OrbitProcessor::syncBeats (0.40f), 1.0);
        expectEquals (OrbitProcessor::syncBeats (1.0f), 0.125);

        beginTest ("Orbit: PHASER sin profundidad ni realimentacion es un all-pass (nivel plano)");
        for (int st = 0; st < 2; ++st)
            for (double f : { 150.0, 1000.0, 6000.0 })
            {
                Params p (ob);
                p.setValue (ob, "type", 0); p.setValue (ob, "depth", 0); p.setValue (ob, "feedback", 0);
                p.setValue (ob, "mix", 100); p.setValue (ob, "stages", st);
                OrbitProcessor r; r.bindParams (p.block);
                auto sm = sine (f, fs, 0.3f);
                const auto s = runStereo (r, fs, [&] (long n, float& l, float& rr) { l = rr = sm (n); });
                expect (std::abs (db (s.outL, s.inL)) < 0.05, juce::String (f) + " Hz: " + juce::String (db (s.outL, s.inL), 3) + " dB");
            }

        beginTest ("Orbit: FLANGER fijo en 1 ms con MIX 50 % deja un valle en 500 Hz");
        for (double f : { 500.0, 1000.0 })
        {
            Params p (ob);
            p.setValue (ob, "type", 1); p.setValue (ob, "depth", 0); p.setValue (ob, "feedback", 0);
            p.setValue (ob, "mix", 50); p.setValue (ob, "manual", 0.9 / 4.9 * 100.0);
            OrbitProcessor r; r.bindParams (p.block);
            auto sm = sine (f, fs, 0.3f);
            const auto s = runStereo (r, fs, [&] (long n, float& l, float& rr) { l = rr = sm (n); });
            const double g = db (s.outL, s.inL);
            expect (f < 700 ? g < -25.0 : std::abs (g) < 0.2, juce::String (f) + " Hz: " + juce::String (g, 2) + " dB");
        }

        beginTest ("Orbit: TREMOLO al 100 % llega casi a silencio y SPREAD 180 lo vuelve auto-pan");
        {
            Params p (ob);
            p.setValue (ob, "type", 2); p.setValue (ob, "depth", 100); p.setValue (ob, "mix", 100);
            p.setValue (ob, "rate", 2.0); p.setValue (ob, "spread", 180); p.setValue (ob, "shape", 0);
            OrbitProcessor r; r.bindParams (p.block);
            r.prepare (fs, 256, 2);
            juce::AudioBuffer<float> b (2, 256);
            ProcessContext ctx;
            auto sm = sine (3000.0, fs, 0.5f);
            double lo = 1e9, hi = 0; long ph = 0;
            std::vector<double> envL, envR;
            for (int k = 0; k < 600; ++k)
            {
                for (int i = 0; i < 256; ++i, ++ph) b.setSample (0, i, sm (ph)), b.setSample (1, i, sm (ph));
                r.process (b, 256, ctx);
                if (k < 100) continue;
                const double eL = rms (b.getReadPointer (0), 256), eR = rms (b.getReadPointer (1), 256);
                lo = juce::jmin (lo, eL); hi = juce::jmax (hi, eL);
                envL.push_back (eL); envR.push_back (eR);
            }
            double mL = 0, mR = 0; for (size_t i = 0; i < envL.size(); ++i) { mL += envL[i]; mR += envR[i]; }
            mL /= (double) envL.size(); mR /= (double) envR.size();
            double cross = 0, ll = 0, rr2 = 0;
            for (size_t i = 0; i < envL.size(); ++i) { cross += (envL[i] - mL) * (envR[i] - mR); ll += (envL[i] - mL) * (envL[i] - mL); rr2 += (envR[i] - mR) * (envR[i] - mR); }
            const double ref = 0.5 / std::sqrt (2.0);
            expect (db (lo, ref) < -20.0, "minimo " + juce::String (db (lo, ref), 1) + " dB");
            expect (std::abs (db (hi, ref)) < 0.5, "maximo " + juce::String (db (hi, ref), 2) + " dB");
            expect (cross / std::sqrt (ll * rr2) < -0.9, "envolventes L/R en contrafase: " + juce::String (cross / std::sqrt (ll * rr2), 3));
        }

        beginTest ("Orbit: SYNC con el transporte andando ancla el LFO al compas");
        {
            Params p (ob);
            p.setValue (ob, "type", 2); p.setValue (ob, "depth", 100); p.setValue (ob, "mix", 100);
            p.setValue (ob, "sync", 1); p.set (ob, "rate", 0.40f);            // 1/4: un ciclo por negra
            p.setValue (ob, "spread", 0);
            for (double start : { 0.0, 0.5 })
            {
                OrbitProcessor r; r.bindParams (p.block);
                r.prepare (fs, 480, 2);
                juce::AudioBuffer<float> b (2, 480);
                ProcessContext ctx; ctx.bpm = 120; ctx.isPlaying = true; ctx.ppqPosition = start;
                for (int i = 0; i < 480; ++i) b.setSample (0, i, 1.0f), b.setSample (1, i, 1.0f);
                r.process (b, 480, ctx);
                // a 120 bpm una negra = 24000 muestras; fase 0 -> LFO 0 -> ganancia 0.5; fase 0.5 -> igual; la pendiente cambia de signo
                const float g0 = b.getSample (0, 0), g1 = b.getSample (0, 479);
                expect (std::abs (g0 - 0.5f) < 0.02f, "ganancia al inicio " + juce::String (g0));
                expect (start == 0.0 ? g1 > g0 : g1 < g0, "pendiente con ppq " + juce::String (start));
            }
        }
    }
};
static ImageModRackTests imageModRackTests;

//==============================================================================
namespace
{
/** Corre un mono (L = R) generado por gen(n) y devuelve el canal 'ch' de salida entero. */
template <typename Gen>
std::vector<float> runMono (RackProcessor& r, double fs, Gen gen, int total, int ch = 0, int block = 512)
{
    r.prepare (fs, block, 2);
    juce::AudioBuffer<float> b (2, block);
    ProcessContext ctx;
    std::vector<float> y; y.reserve ((size_t) total);
    for (long ph = 0; (int) y.size() < total;)
    {
        for (int i = 0; i < block; ++i, ++ph) { const float x = gen (ph); b.setSample (0, i, x); b.setSample (1, i, x); }
        r.process (b, block, ctx);
        for (int i = 0; i < block && (int) y.size() < total; ++i) y.push_back (b.getSample (ch, i));
    }
    return y;
}
/** Amplitud de la componente de frecuencia f (DFT de una sola banda) en y[from, to). */
double tone (const std::vector<float>& y, double fs, double f, int from, int to)
{
    double re = 0, im = 0;
    for (int i = from; i < to; ++i) { const double w = 2.0 * juce::MathConstants<double>::pi * f * i / fs; re += y[(size_t) i] * std::cos (w); im += y[(size_t) i] * std::sin (w); }
    return 2.0 * std::sqrt (re * re + im * im) / (to - from);
}
double rmsRange (const std::vector<float>& y, int from, int to) { double a = 0; for (int i = from; i < to; ++i) a += (double) y[(size_t) i] * y[(size_t) i]; return std::sqrt (a / (to - from)); }
double peakOf (const std::vector<float>& y, int from) { double p = 0; for (size_t i = (size_t) from; i < y.size(); ++i) p = juce::jmax (p, (double) std::abs (y[i])); return p; }
}

struct FinalRackTests : juce::UnitTest
{
    FinalRackTests() : juce::UnitTest ("Nova, Gemini, Vulcan, Umbra y Nimbus", "RackSuite") {}
    void runTest() override
    {
        const auto& nv = SpecRegistry::get().rack (RackType::nova);
        const auto& gm = SpecRegistry::get().rack (RackType::gemini);
        const auto& vl = SpecRegistry::get().rack (RackType::vulcan);
        const auto& um = SpecRegistry::get().rack (RackType::umbra);
        const auto& nb = SpecRegistry::get().rack (RackType::nimbus);
        const double fs = 48000;
        const auto pi2 = 2.0 * juce::MathConstants<double>::pi;

        beginTest ("Orden de parametros = enums de C++");
        expectEquals (nv.indexOf ("delta"), (int) NovaProcessor::delta);
        expectEquals (nv.indexOf ("meter_mode"), (int) NovaProcessor::meterMode);
        expectEquals (gm.indexOf ("wet"), (int) GeminiProcessor::wet);
        expectEquals (gm.indexOf ("meter_mode"), (int) GeminiProcessor::meterMode);
        expectEquals (vl.indexOf ("type"), (int) VulcanProcessor::type_);
        expectEquals (vl.indexOf ("gate"), (int) VulcanProcessor::gate);
        expectEquals (vl.indexOf ("meter_mode"), (int) VulcanProcessor::meterMode);
        expectEquals (um.indexOf ("range"), (int) UmbraProcessor::range);
        expectEquals (um.indexOf ("meter_mode"), (int) UmbraProcessor::meterMode);
        expectEquals (nb.indexOf ("meter"), (int) NimbusProcessor::meter);
        expectEquals (nb.indexOf ("lowcut"), (int) NimbusProcessor::lowcut);
        expectEquals (nb.indexOf ("meter_mode"), (int) NimbusProcessor::meterMode);

        // ---------------------------------------------------------------- Nova
        beginTest ("Nova: debajo del techo no cambia nada; el techo se respeta");
        {
            Params p (nv); NovaProcessor r; r.bindParams (p.block);
            const double g = steadyGainDb (r, fs, 1000, 0.1f);
            expect (std::abs (g) < 0.05, "nivel bajo: " + juce::String (g, 3) + " dB");
            for (int o = 0; o < 2; ++o)
            {
                Params q (nv); q.setValue (nv, "input", 12); q.setValue (nv, "ceiling", -6); q.setValue (nv, "soft", 0); q.setValue (nv, "overs", o);
                NovaProcessor rr; rr.bindParams (q.block);
                const auto y = runMono (rr, fs, [&] (long n) { return 0.9f * (float) std::sin (pi2 * 997.0 * n / fs); }, 48000);
                const double pk = peakOf (y, 4000), c = dbToGain (-6.0);
                // sin sobremuestreo el corte es exacto; con OVERS el filtro de bajada puede pasarse un poco (picos entre muestras)
                expect (o == 0 ? pk <= c * 1.0001 : pk <= c * 1.12, "OVERS " + juce::String (o) + ": pico " + juce::String (20 * std::log10 (pk), 2) + " dBFS");
                expect (pk > c * 0.95);
            }
        }
        beginTest ("Nova: SOFT nunca pasa del techo y MATCH iguala el nivel bajo");
        for (int k = 0; k <= 20; ++k)
            for (float x : { 0.1f, 0.5f, 0.9f, 1.5f, 4.0f, 50.0f })
            {
                const float y = NovaProcessor::clip (x, 0.5f, k / 20.0f);
                expect (y <= 0.5f + 1e-6f && y >= 0.0f);
                expect (NovaProcessor::clip (-x, 0.5f, k / 20.0f) == -y);
            }
        {
            Params p (nv); p.setValue (nv, "input", 12); p.setValue (nv, "match", 1);
            NovaProcessor r; r.bindParams (p.block);
            const double g = steadyGainDb (r, fs, 1000, 0.01f);
            expect (std::abs (g) < 0.1, "MATCH: " + juce::String (g, 3) + " dB");
        }
        beginTest ("Nova: DELTA calla si no hay recorte (con y sin OVERS) y la latencia no cambia");
        for (int o = 0; o < 2; ++o)
        {
            Params p (nv); p.setValue (nv, "delta", 1); p.setValue (nv, "overs", o);
            NovaProcessor r; r.bindParams (p.block);
            const auto y = runMono (r, fs, [&] (long n) { return 0.1f * (float) std::sin (pi2 * 1000.0 * n / fs); }, 24000);
            expect (rmsRange (y, 4000, 24000) < 1.0e-6, "DELTA residuo " + juce::String (rmsRange (y, 4000, 24000)));
            const int lat = r.getLatencySamples();
            Params p2 (nv); p2.setValue (nv, "overs", 1 - o);
            NovaProcessor r2; r2.bindParams (p2.block); r2.prepare (fs, 512, 2);
            expectEquals (r2.getLatencySamples(), lat);
        }

        // ---------------------------------------------------------------- Gemini
        beginTest ("Gemini: MIX 0 no toca la senal; las voces suben y bajan la afinacion");
        {
            Params p (gm); p.setValue (gm, "mix", 0);
            GeminiProcessor r; r.bindParams (p.block);
            const double g = steadyGainDb (r, fs, 500, 0.3f);
            expect (std::abs (g) < 1.0e-4, juce::String (g, 6));

            Params q (gm);
            q.setValue (gm, "wet", 1); q.setValue (gm, "detune", 20); q.setValue (gm, "delay", 0);
            q.setValue (gm, "human", 0); q.setValue (gm, "hpf", 0); q.setValue (gm, "width", 100);
            for (int side = 0; side < 2; ++side)
            {
                GeminiProcessor rr; rr.bindParams (q.block);
                const auto y = runMono (rr, fs, [&] (long n) { return 0.3f * (float) std::sin (pi2 * 1000.0 * n / fs); }, 3 * 48000, side);
                double best = 0, bestF = 0;
                for (double f = 975; f <= 1025; f += 0.25) { const double a = tone (y, fs, f, 48000, 3 * 48000); if (a > best) { best = a; bestF = f; } }
                const double want = 1000.0 * std::exp2 ((side == 0 ? 20.0 : -20.0) / 1200.0);
                expect (std::abs (bestF - want) < 1.0, (side == 0 ? "L " : "R ") + juce::String (bestF, 2) + " Hz (esperado " + juce::String (want, 2) + ")");
            }
        }

        // ---------------------------------------------------------------- Vulcan
        beginTest ("Vulcan: BLEND 0 es limpio; DRIVE agrega distorsion en cada circuito");
        {
            Params p (vl); p.setValue (vl, "mix", 0);
            VulcanProcessor r; r.bindParams (p.block);
            expect (std::abs (steadyGainDb (r, fs, 1000, 0.3f)) < 1.0e-3);
            Params b (vl); b.setValue (vl, "type", 0); b.setValue (vl, "drive", 0);
            VulcanProcessor rb; rb.bindParams (b.block);
            const double clean = thdPercent (rb, fs, 0.05f);
            expect (clean < 1.0, "BOOST limpio: " + juce::String (clean, 3) + " %");
            for (int mode = 1; mode < 4; ++mode)
            {
                Params lo (vl), hi (vl);
                lo.setValue (vl, "type", mode); lo.setValue (vl, "drive", 0);
                hi.setValue (vl, "type", mode); hi.setValue (vl, "drive", 100);
                VulcanProcessor r0, r1; r0.bindParams (lo.block); r1.bindParams (hi.block);
                const double t0 = thdPercent (r0, fs, 0.05f), t1 = thdPercent (r1, fs, 0.05f);
                expect (t1 > 10.0 && t1 > t0, "modo " + juce::String (mode) + ": " + juce::String (t0, 1) + " % -> " + juce::String (t1, 1) + " %");
            }
        }

        // ---------------------------------------------------------------- Umbra
        beginTest ("Umbra: octava abajo, dos abajo y arriba de una nota de 220 Hz");
        {
            Params p (um); p.setValue (um, "sub1", 0);
            UmbraProcessor r; r.bindParams (p.block);
            expect (std::abs (steadyGainDb (r, fs, 220, 0.3f)) < 1.0e-4);
            struct Case { const char* id; double f; };
            for (auto cs : { Case { "sub1", 110.0 }, Case { "sub2", 55.0 }, Case { "up", 440.0 } })
            {
                Params q (um);
                q.setValue (um, "dry", 0); q.setValue (um, "sub1", 0); q.setValue (um, cs.id, 100); q.setValue (um, "tone", 3200);
                UmbraProcessor rr; rr.bindParams (q.block);
                const auto y = runMono (rr, fs, [&] (long n) { return 0.3f * (float) std::sin (pi2 * 220.0 * n / fs); }, 96000);
                const double a = tone (y, fs, cs.f, 48000, 96000), a0 = tone (y, fs, 220.0, 48000, 96000);
                expect (a > 0.05 && a > 3.0 * a0, juce::String (cs.id) + ": " + juce::String (a, 3) + " en " + juce::String (cs.f) + " Hz, " + juce::String (a0, 3) + " en 220 Hz");
            }
            Params g (um); g.setValue (um, "dry", 0); g.setValue (um, "sub1", 100);
            UmbraProcessor rg; rg.bindParams (g.block);
            const auto y = runMono (rg, fs, [&] (long n) { return 3.0e-4f * (float) std::sin (pi2 * 220.0 * n / fs); }, 48000);
            expect (rmsRange (y, 24000, 48000) < 1.0e-6, "GATE: " + juce::String (rmsRange (y, 24000, 48000)));
        }

        // ---------------------------------------------------------------- Nimbus
        beginTest ("Nimbus: sin reduccion ni zumbido devuelve la entrada retrasada (reconstruccion exacta)");
        {
            Params p (nb); p.setValue (nb, "reduction", 0);
            NimbusProcessor r; r.bindParams (p.block); r.prepare (fs, 512, 2);
            const int lat = r.getLatencySamples();
            std::mt19937 rng (7); std::normal_distribution<float> nd (0.0f, 0.1f);
            std::vector<float> in (48000); for (auto& v : in) v = nd (rng);
            const auto y = runMono (r, fs, [&] (long n) { return in[(size_t) n % in.size()]; }, 40000);
            double err = 0; for (int i = lat; i < 40000; ++i) err = juce::jmax (err, (double) std::abs (y[(size_t) i] - in[(size_t) (i - lat)]));
            expect (err < 1.0e-4, "error maximo " + juce::String (err) + " (latencia " + juce::String (lat) + ")");
        }
        beginTest ("Nimbus: baja el ruido de fondo y deja pasar la musica");
        {
            std::mt19937 rng (3); std::normal_distribution<float> nd (0.0f, dbToGain (-50.0));
            std::vector<float> noise (5 * 48000); for (auto& v : noise) v = nd (rng);
            Params p (nb); p.setValue (nb, "reduction", 20);
            NimbusProcessor r; r.bindParams (p.block);
            const auto y = runMono (r, fs, [&] (long n) { return noise[(size_t) n]; }, 4 * 48000);
            const double red = 20.0 * std::log10 (rmsRange (y, 3 * 48000, 4 * 48000) / rmsRange (noise, 3 * 48000, 4 * 48000));
            expect (red < -12.0, "ruido solo: " + juce::String (red, 1) + " dB");

            // golpes de un tono (250 ms si, 250 ms no) sobre el mismo ruido
            auto burst = [&] (long n) { const bool on = (n / 12000) % 2 == 0; return noise[(size_t) n] + (on ? 0.25f * (float) std::sin (pi2 * 1000.0 * n / fs) : 0.0f); };
            NimbusProcessor r2; r2.bindParams (p.block); r2.prepare (fs, 512, 2);
            const int lat = r2.getLatencySamples();
            const auto z = runMono (r2, fs, burst, 5 * 48000);
            for (int k : { 14, 16, 18 })   // golpes de la parte final, sin los bordes
            {
                const int a = k * 12000 + 2000, b = (k + 1) * 12000 - 2000;
                const double out = rmsRange (z, a + lat, b + lat), ref = 0.25 / std::sqrt (2.0);
                expect (std::abs (20.0 * std::log10 (out / ref)) < 1.0, "tono " + juce::String (k) + ": " + juce::String (20.0 * std::log10 (out / ref), 2) + " dB");
            }
        }
        beginTest ("Nimbus: HUM quita 50 Hz y no toca 1 kHz");
        {
            Params p (nb); p.setValue (nb, "reduction", 0); p.setValue (nb, "hum", 40); p.setValue (nb, "harmonics", 1);
            NimbusProcessor r; r.bindParams (p.block);
            const double g50 = steadyGainDb (r, fs, 50, 0.3f);
            expect (g50 < -25.0, "50 Hz: " + juce::String (g50, 1) + " dB");
            Params q (nb); q.setValue (nb, "reduction", 0); q.setValue (nb, "hum", 40); q.setValue (nb, "harmonics", 8);
            NimbusProcessor r2; r2.bindParams (q.block);
            const double g1k = steadyGainDb (r2, fs, 1000, 0.3f);
            expect (std::abs (g1k) < 0.2, "1 kHz: " + juce::String (g1k, 3) + " dB");
            Params h (nb); h.setValue (nb, "reduction", 0); h.setValue (nb, "hum", 40); h.setValue (nb, "harmonics", 4); h.setValue (nb, "hz60", 1);
            NimbusProcessor r3; r3.bindParams (h.block);
            const double g180 = steadyGainDb (r3, fs, 180, 0.3f);
            expect (g180 < -25.0, "60 HZ, 3er armonico: " + juce::String (g180, 1) + " dB");
        }
    }
};
static FinalRackTests finalRackTests;

//==============================================================================
struct LyraTests : juce::UnitTest
{
    LyraTests() : juce::UnitTest ("Lyra", "RackSuite") {}

    /** Frecuencia dominante de la salida entre lo y hi (busqueda fina con DFT de una banda). */
    static double peakHz (const std::vector<float>& y, double fs, double lo, double hi, int from, int to)
    {
        double best = 0, bestF = lo;
        for (double f = lo; f <= hi; f += 0.1) { const double a = tone (y, fs, f, from, to); if (a > best) { best = a; bestF = f; } }
        return bestF;
    }
    /** Voz sintetica: diente de sierra con limite de banda (8 armonicos) — mas parecida a una voz que un seno. */
    static auto voice (double f, double fs, float amp)
    {
        return [=] (long n) {
            double s = 0;
            for (int k = 1; k <= 8; ++k) s += std::sin (2.0 * juce::MathConstants<double>::pi * f * k * (double) n / fs) / k;
            return amp * 0.5f * (float) s;
        };
    }

    void runTest() override
    {
        const auto& ly = SpecRegistry::get().rack (RackType::lyra);
        const double fs = 48000;

        beginTest ("Orden de parametros = enum de C++");
        expectEquals (ly.indexOf ("n_b"), (int) LyraProcessor::nB);
        expectEquals (ly.indexOf ("speed"), (int) LyraProcessor::speed);
        expectEquals (ly.indexOf ("range"), (int) LyraProcessor::range);
        expectEquals (ly.indexOf ("power"), (int) LyraProcessor::power);

        beginTest ("Nota destino: la habilitada mas cercana, con histeresis");
        const int cMajor = (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11);
        expectEquals (LyraProcessor::nearestAllowed (69.3, 0xfff, -1), 69);
        expectEquals (LyraProcessor::nearestAllowed (70.4, cMajor, -1), 71);   // A#: mas cerca de B
        expectEquals (LyraProcessor::nearestAllowed (69.6, cMajor, -1), 69);
        expectEquals (LyraProcessor::nearestAllowed (69.55, 0xfff, 69), 69);   // histeresis
        expectEquals (LyraProcessor::nearestAllowed (61.0, 0, -1), 61);        // sin notas = cromatica

        beginTest ("Sin correccion ni transposicion es un retardo puro");
        {
            Params p (ly); p.setValue (ly, "amount", 0);
            LyraProcessor r; r.bindParams (p.block); r.prepare (fs, 512, 2);
            const int lat = r.getLatencySamples();
            expect (lat > 0 && lat < (int) (0.016 * fs), "latencia " + juce::String (lat));
            auto v = voice (220.0, fs, 0.4f);
            const auto y = runMono (r, fs, v, 24000);
            double err = 0; for (int i = lat; i < 24000; ++i) err = juce::jmax (err, (double) std::abs (y[(size_t) i] - v (i - lat)));
            expect (err < 1.0e-5, "error " + juce::String (err));
        }

        beginTest ("Deteccion: menos de 3 cents de error de 70 Hz a 1 kHz");
        for (double f : { 70.0, 110.0, 196.0, 261.63, 440.0, 659.0, 987.0 })
        {
            Params p (ly); p.setValue (ly, "amount", 0);
            p.setValue (ly, "range", f < 100 ? 0 : f > 800 ? 2 : 1);
            LyraProcessor r; r.bindParams (p.block);
            runMono (r, fs, voice (f, fs, 0.3f), 12000);
            const double c = 1200.0 * std::log2 (r.detectedHz() / f);
            expect (std::abs (c) < 3.0, juce::String (f) + " Hz -> " + juce::String (r.detectedHz(), 2) + " Hz (" + juce::String (c, 2) + " ct)");
        }

        beginTest ("Corrige a la nota: cromatica, escala de Do mayor, FLEX y TRANSPOSE");
        struct Case { double in; const char* what; int scale; double flex, trans, want; };
        for (auto cs : { Case { 226.0, "cromatica (A3 +46 ct)", 0xfff, 0, 0, 220.0 },
                         Case { 214.0, "cromatica (A3 -48 ct)", 0xfff, 0, 0, 220.0 },
                         Case { 238.0, "Do mayor (A#3 +36 ct -> B3)", cMajor, 0, 0, 246.94 },
                         Case { 222.0, "FLEX 25 ct (A3 +16 ct, no se toca)", 0xfff, 25, 0, 222.0 },
                         Case { 220.0, "TRANSPOSE +7", 0xfff, 0, 7, 329.63 } })
        {
            Params p (ly);
            p.setValue (ly, "speed", 0); p.setValue (ly, "flex", cs.flex); p.setValue (ly, "transpose", cs.trans);
            for (int k = 0; k < 12; ++k) p.setValue (ly, ly.params[(size_t) k].id.toRawUTF8(), (cs.scale >> k) & 1);
            LyraProcessor r; r.bindParams (p.block);
            const auto y = runMono (r, fs, voice (cs.in, fs, 0.3f), 3 * 48000);
            const double got = peakHz (y, fs, cs.want - 12, cs.want + 12, 48000, 3 * 48000);
            const double err = 1200.0 * std::log2 (got / cs.want);
            expect (std::abs (err) < 4.0, juce::String (cs.what) + ": " + juce::String (got, 2) + " Hz (" + juce::String (err, 1) + " ct)");
        }

        beginTest ("RETUNE lento tarda en llegar; las pausas no rompen nada");
        {
            Params p (ly); p.setValue (ly, "speed", 400);
            LyraProcessor r; r.bindParams (p.block);
            const auto y = runMono (r, fs, voice (226.0, fs, 0.3f), 24000);
            const double got = peakHz (y, fs, 210, 235, 4800, 14400);   // 0.1-0.3 s: aun cerca de la entrada
            expect (got > 223.0, "a los 200 ms: " + juce::String (got, 2) + " Hz");
            Params q (ly); q.setValue (ly, "speed", 0);
            LyraProcessor r2; r2.bindParams (q.block);
            auto v = voice (226.0, fs, 0.3f);
            const auto z = runMono (r2, fs, [&] (long n) { return (n / 9600) % 2 == 0 ? v (n) : 0.0f; }, 5 * 48000);
            bool finite = true; for (auto s : z) finite = finite && std::isfinite (s) && std::abs (s) < 2.0f;
            expect (finite);
        }
    }
};
static LyraTests lyraTests;

//==============================================================================
struct PitchFilterRackTests : juce::UnitTest
{
    PitchFilterRackTests() : juce::UnitTest ("Vega, Quasar, Sirius", "RackSuite") {}
    static constexpr double pi2 = 2.0 * juce::MathConstants<double>::pi;

    static double peakHz (const std::vector<float>& y, double fs, double centre, int from, int to)
    {
        double best = 0, bestF = centre;
        for (double f = centre * 0.97; f <= centre * 1.03; f += centre * 0.0002) { const double a = tone (y, fs, f, from, to); if (a > best) { best = a; bestF = f; } }
        return bestF;
    }
    static auto voice (double f, double fs, float amp)
    {
        return [=] (long n) {
            double s = 0;
            for (int k = 1; k <= 8; ++k) s += std::sin (pi2 * f * k * (double) n / fs) / k;
            return amp * 0.5f * (float) s;
        };
    }
    static double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }

    void runTest() override
    {
        const double fs = 48000;
        const auto& vg = SpecRegistry::get().rack (RackType::vega);
        const auto& qs = SpecRegistry::get().rack (RackType::quasar);
        const auto& sr = SpecRegistry::get().rack (RackType::sirius);

        beginTest ("Orden de parametros = enum de C++");
        expectEquals (vg.indexOf ("glide"), (int) VegaProcessor::glide);
        expectEquals (vg.indexOf ("mode"), (int) VegaProcessor::mode);
        expectEquals (vg.indexOf ("wide"), (int) VegaProcessor::wide);
        expectEquals (vg.indexOf ("meter_mode"), (int) VegaProcessor::meterMode);
        expectEquals (qs.indexOf ("output"), (int) QuasarProcessor::output);
        expectEquals (qs.indexOf ("stereo"), (int) QuasarProcessor::stereo);
        expectEquals (qs.indexOf ("meter_mode"), (int) QuasarProcessor::meterMode);
        expectEquals (sr.indexOf ("mode"), (int) SiriusProcessor::mode);
        expectEquals (sr.indexOf ("air"), (int) SiriusProcessor::air);
        expectEquals (sr.indexOf ("meter_mode"), (int) SiriusProcessor::meterMode);

        beginTest ("Vega: en 0 semitonos es un retardo puro (normal y HQ)");
        for (bool hq : { false, true })
        {
            Params p (vg); p.setValue (vg, "hq", hq ? 1 : 0);
            VegaProcessor r; r.bindParams (p.block); r.prepare (fs, 512, 2);
            const int lat = r.getLatencySamples();
            expectEquals (lat, hq ? 2048 : 1024);
            auto v = voice (220.0, fs, 0.4f);
            const auto y = runMono (r, fs, v, 24000);
            double err = 0; for (int i = lat; i < 24000; ++i) err = juce::jmax (err, (double) std::abs (y[(size_t) i] - v (i - lat)));
            expect (err < 1.0e-4, "error " + juce::String (err));
        }

        beginTest ("Vega: transporta a la nota exacta (menos de 5 cents)");
        struct Case { double in; int st; };
        for (auto cs : { Case { 220.0, 7 }, Case { 110.0, -2 }, Case { 440.0, -12 }, Case { 196.0, 12 }, Case { 82.41, -5 } })
            for (bool keepF : { true, false })
            {
                Params p (vg); p.setValue (vg, "pitch", cs.st); p.setValue (vg, "keep", keepF ? 1 : 0);
                VegaProcessor r; r.bindParams (p.block);
                const auto y = runMono (r, fs, voice (cs.in, fs, 0.3f), 48000);
                const double want = cs.in * std::pow (2.0, cs.st / 12.0);
                const double got = peakHz (y, fs, want, 12000, 48000);
                expect (std::abs (cents (got, want)) < 5.0, juce::String (cs.in) + " Hz " + juce::String (cs.st) + " st -> " + juce::String (got, 2) + " Hz");
                const double a = tone (y, fs, got, 12000, 48000);
                expect (a > 0.08, "nivel de la fundamental " + juce::String (a));
            }

        beginTest ("Vega DROP: en 0 semitonos es un retardo puro de 12 ms");
        {
            Params p (vg); p.setValue (vg, "mode", 1);
            VegaProcessor r; r.bindParams (p.block); r.prepare (fs, 512, 2);
            const int lat = r.getLatencySamples();
            expect (lat > (int) (0.010 * fs) && lat < (int) (0.014 * fs), "latencia " + juce::String (lat));
            auto v = voice (110.0, fs, 0.4f);
            const auto y = runMono (r, fs, v, 24000);
            double err = 0; for (int i = lat; i < 24000; ++i) err = juce::jmax (err, (double) std::abs (y[(size_t) i] - v (i - lat)));
            expect (err < 1.0e-5, "error " + juce::String (err));
        }

        beginTest ("Vega DROP: transporta acordes exacto (La mayor -2 y +7, power chord -12)");
        for (int st : { -2, -12, 7 })
        {
            Params p (vg); p.setValue (vg, "pitch", st); p.setValue (vg, "mode", 1);
            VegaProcessor r; r.bindParams (p.block);
            // triada completa en -2 y +7; en -12 un power chord (raiz + quinta), el uso tipico de la octava abajo
            const std::vector<double> notes = st == -12 ? std::vector<double> { 110.0, 164.81 } : std::vector<double> { 220.0, 277.18, 329.63 };
            const auto y = runMono (r, fs, [&] (long n) { float s = 0; for (double f : notes) s += 0.2f * (float) std::sin (pi2 * f * n / fs); return s; }, 72000);
            for (double f : notes)
            {
                const double want = f * std::pow (2.0, st / 12.0), got = peakHz (y, fs, want, 24000, 72000);
                expect (std::abs (cents (got, want)) < 5.0, juce::String (st) + " st: " + juce::String (f) + " -> " + juce::String (got, 2));
                expect (tone (y, fs, got, 24000, 72000) > 0.12, "nivel " + juce::String (tone (y, fs, got, 24000, 72000)));
                bool lands = false; for (double g : notes) lands = lands || std::abs (g * std::pow (2.0, st / 12.0) - f) < 1.0;
                if (st != -12 && ! lands) expect (tone (y, fs, f, 24000, 72000) < 0.02, "queda la nota original " + juce::String (tone (y, fs, f, 24000, 72000)));
            }
        }

        beginTest ("Vega: KEEP FORMANT deja el formante en su lugar");
        {
            // tren de pulsos de 150 Hz (armonicos planos) por un formante en 1 kHz; +5 semitonos
            dsp::SvfCoefs bp; bp.set (dsp::SvfShape::bandpass, fs, 1000.0, 4.0, 0.0);
            std::vector<float> src (96000);
            dsp::SvfState st;
            for (size_t n = 0; n < src.size(); ++n)
            {
                double s = 0; for (int k = 1; k <= 60; ++k) s += std::cos (pi2 * 150.0 * k * (double) n / fs);
                src[n] = st.process (bp, 0.01f * (float) s);
            }
            const double f0 = 150.0 * std::pow (2.0, 5.0 / 12.0);
            auto strongest = [&] (bool keepF) {
                Params p (vg); p.setValue (vg, "pitch", 5); p.setValue (vg, "keep", keepF ? 1 : 0);
                VegaProcessor r; r.bindParams (p.block);
                const auto y = runMono (r, fs, [&] (long n) { return src[(size_t) n]; }, 96000);
                int best = 1; double bestA = 0;
                for (int k = 1; k <= 15; ++k) { const double a = tone (y, fs, f0 * k, 24000, 96000); if (a > bestA) { bestA = a; best = k; } }
                return best;
            };
            const int kKeep = strongest (true), kFree = strongest (false);
            expectEquals (kKeep, 5);                                  // 5 x 200 Hz = 1 kHz: el formante no se movio
            expect (kFree == 6 || kFree == 7, "sin KEEP el formante sube con la nota: armonico " + juce::String (kFree));
        }

        beginTest ("Vega: VOICE 2 suma la armonia a la voz");
        {
            Params p (vg); p.setValue (vg, "voice2", 7); p.setValue (vg, "level2", 100);
            VegaProcessor r; r.bindParams (p.block);
            const auto y = runMono (r, fs, [&] (long n) { return 0.3f * (float) std::sin (pi2 * 220.0 * n / fs); }, 48000);
            const double a1 = tone (y, fs, 220.0, 12000, 48000), a2 = tone (y, fs, peakHz (y, fs, 329.63, 12000, 48000), 12000, 48000);
            expect (a1 > 0.25 && a2 > 0.1, juce::String (a1) + " / " + juce::String (a2));
        }

        beginTest ("Vega: ROBOT suena y no explota");
        for (int md : { 2 })
        {
            Params p (vg); p.setValue (vg, "mode", md);
            VegaProcessor r; r.bindParams (p.block);
            const auto y = runMono (r, fs, voice (180.0, fs, 0.3f), 48000);
            const double lv = rmsRange (y, 12000, 48000);
            expect (lv > 0.02 && lv < 0.5, "nivel " + juce::String (lv));
        }

        beginTest ("Quasar: MIX 0 no toca la señal");
        {
            Params p (qs); p.setValue (qs, "mix", 0);
            QuasarProcessor r; r.bindParams (p.block);
            auto v = voice (220.0, fs, 0.4f);
            const auto y = runMono (r, fs, v, 24000);
            double err = 0; for (int i = 0; i < 24000; ++i) err = juce::jmax (err, (double) std::abs (y[(size_t) i] - v (i)));
            expect (err < 1.0e-6, "error " + juce::String (err));
        }

        beginTest ("Quasar: PEDAL de talon a punta barre de graves a agudos");
        {
            auto level = [&] (float pedalPos, double f) {
                Params p (qs); p.setValue (qs, "mode", 2); p.set (qs, "freq", pedalPos);
                QuasarProcessor r; r.bindParams (p.block);
                const auto y = runMono (r, fs, [&] (long n) { return 0.2f * (float) std::sin (pi2 * f * n / fs); }, 24000);
                return rmsRange (y, 12000, 24000);
            };
            expect (level (0.0f, 300.0) > 4.0 * level (1.0f, 300.0), "300 Hz");
            expect (level (1.0f, 2500.0) > 4.0 * level (0.0f, 2500.0), "2.5 kHz");
        }

        beginTest ("Quasar: ENV abre el filtro con la dinamica");
        {
            auto hzFor = [&] (float amp) {
                Params p (qs);   // ENV, FREQ 400 Hz, RANGE +2 oct, SENS 18 dB
                QuasarProcessor r; r.bindParams (p.block);
                runMono (r, fs, [&] (long n) { return amp * (float) std::sin (pi2 * 220.0 * n / fs); }, 24000);
                return (double) r.currentHz();
            };
            const double quiet = hzFor (0.01f), loud = hzFor (0.5f);
            expect (quiet < 520.0, "suave " + juce::String (quiet));
            expect (loud > 1400.0, "fuerte " + juce::String (loud));
        }

        beginTest ("Quasar: AUTO barre RANGE octavas con el LFO");
        {
            Params p (qs); p.setValue (qs, "mode", 1); p.setValue (qs, "rate", 1.0);
            QuasarProcessor r; r.bindParams (p.block); r.prepare (fs, 256, 2);
            juce::AudioBuffer<float> b (2, 256); ProcessContext ctx;
            double lo = 1e9, hi = 0;
            for (int k = 0; k < 2 * 48000 / 256; ++k)
            {
                for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) b.setSample (c, i, 0.1f * (float) std::sin (pi2 * 300.0 * (k * 256 + i) / fs));
                r.process (b, 256, ctx);
                if (k > 10) { lo = juce::jmin (lo, (double) r.currentHz()); hi = juce::jmax (hi, (double) r.currentHz()); }
            }
            expect (hi / lo > 3.5 && hi / lo < 4.5, juce::String (lo) + " .. " + juce::String (hi));
        }

        beginTest ("Sirius: AMOUNT y BASS en 0 no tocan la señal");
        {
            Params p (sr); p.setValue (sr, "amount", 0);
            SiriusProcessor r; r.bindParams (p.block);
            auto v = voice (220.0, fs, 0.4f);
            const auto y = runMono (r, fs, v, 24000);
            double err = 0; for (int i = 0; i < 24000; ++i) err = juce::jmax (err, (double) std::abs (y[(size_t) i] - v (i)));
            expect (err < 1.0e-6, "error " + juce::String (err));
        }

        beginTest ("Sirius: EVEN agrega pares, ODD impares, igual a cualquier nivel");
        {
            auto harm = [&] (int type, float amp, double& h2, double& h3) {
                Params p (sr); p.setValue (sr, "mode", type); p.setValue (sr, "amount", 100); p.setValue (sr, "tune", 2000);
                SiriusProcessor r; r.bindParams (p.block);
                const auto y = runMono (r, fs, [&] (long n) { return amp * (float) std::sin (pi2 * 4000.0 * n / fs); }, 24000);
                const double a1 = tone (y, fs, 4000.0, 6000, 24000);
                h2 = tone (y, fs, 8000.0, 6000, 24000) / a1; h3 = tone (y, fs, 12000.0, 6000, 24000) / a1;
            };
            double e2, e3, o2, o3, q2, q3;
            harm (SiriusProcessor::even, 0.3f, e2, e3);
            harm (SiriusProcessor::odd, 0.3f, o2, o3);
            expect (e2 > 0.03 && e3 < 0.3 * e2, "EVEN " + juce::String (e2) + " " + juce::String (e3));
            expect (o3 > 0.03 && o2 < 0.3 * o3, "ODD " + juce::String (o2) + " " + juce::String (o3));
            harm (SiriusProcessor::even, 0.01f, q2, q3);
            expect (std::abs (20.0 * std::log10 (q2 / e2)) < 3.0, "nivel: " + juce::String (q2) + " vs " + juce::String (e2));
        }

        beginTest ("Sirius: BASS genera armonicos de la fundamental");
        {
            Params p (sr); p.setValue (sr, "amount", 0); p.setValue (sr, "bass", 100); p.setValue (sr, "low", 1);
            SiriusProcessor r; r.bindParams (p.block);
            const auto y = runMono (r, fs, [&] (long n) { return 0.3f * (float) std::sin (pi2 * 45.0 * n / fs); }, 96000);
            const double h = tone (y, fs, 90.0, 24000, 96000) + tone (y, fs, 135.0, 24000, 96000);
            expect (h > 0.01, "armonicos " + juce::String (h));
        }
    }
};
static PitchFilterRackTests pitchFilterRackTests;
