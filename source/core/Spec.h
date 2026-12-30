#pragma once
// Especificacion de parametros (cargada de shared/racks.json) y leyes de perilla (INSTRUCCIONES.md §6.2).
#include <juce_core/juce_core.h>
#include <array>
#include <optional>
#include <vector>

namespace rs
{
enum class RackType : int
{
    solstice = 0, zenith, horizon, corona, twilight, eclipse, flare, meridian, aurora, halo, lumen, dusk, nebula, pulsar, ember, comet, parallax, orbit, nova, gemini, vulcan, umbra, nimbus, lyra, vega, quasar, sirius,
    count,
    prism = 100, equinox = 101, none = -1
};

constexpr int numRackTypes = (int) RackType::count;

enum class ParamKind { knob, sel, toggle };
enum class Law { lin, log, step, purelog };
enum class Ends { none, offLow, offHigh, negInf };

struct ParamSpec
{
    juce::String id;            // p. ej. "threshold"
    juce::String name;          // serigrafia: "THRESHOLD"
    ParamKind kind = ParamKind::knob;
    juce::String unit;
    Law law = Law::lin;
    Ends ends = Ends::none;
    std::array<double, 5> scale {};   // valores impresos (NaN donde hay OFF / -inf)
    juce::StringArray labels;
    juce::StringArray options;        // selectores / etiquetas de 2 posiciones
    bool momentary = false;
    float def = 0.0f;                 // posicion normalizada 0..1 por defecto

    int numOptions() const noexcept { return options.size(); }

    // posicion 0..1 -> valor real. Para OFF / -inf devuelve +-infinity (ver isOff()).
    double toValue (float pos) const noexcept;
    // valor real -> posicion 0..1
    float toPosition (double value) const noexcept;
    // texto con unidad (tooltip, DAW)
    juce::String format (float pos) const;

    bool isOffAt (float pos) const noexcept;
    int  indexAt (float pos) const noexcept;          // selectores
    bool boolAt  (float pos) const noexcept { return pos >= 0.5f; }
    float positionForIndex (int i) const noexcept;
};

struct RackSpec
{
    juce::String key, name, code, type, fn;
    int units = 1;
    RackType rackType = RackType::none;
    std::vector<ParamSpec> params;

    int indexOf (const juce::String& paramId) const noexcept;
    const ParamSpec* find (const juce::String& paramId) const noexcept;
};

class SpecRegistry
{
public:
    static const SpecRegistry& get();

    const RackSpec& rack (RackType t) const;
    const RackSpec* byKey (const juce::String& key) const;
    const RackSpec& prism() const   { return prismSpec; }
    const RackSpec& equinox() const { return equinoxSpec; }
    const std::vector<RackSpec>& racks() const { return rackSpecs; }

    // 80 = el equipo mas grande (Pulsar PS-8: 8 bandas x 9 + 3 globales) con margen
    static constexpr int maxParamsPerRack = 80;

    // Para pruebas: cargar desde texto JSON
    explicit SpecRegistry (const juce::String& jsonText);

private:
    std::vector<RackSpec> rackSpecs;
    RackSpec prismSpec, equinoxSpec;
};

RackType rackTypeFromKey (const juce::String& key) noexcept;
juce::String rackKey (RackType t);

inline float dbToGain (double db) noexcept { return db <= -200.0 ? 0.0f : (float) std::pow (10.0, db / 20.0); }
inline double gainToDb (double g, double floorDb = -120.0) noexcept { return g > 0.0 ? juce::jmax (floorDb, 20.0 * std::log10 (g)) : floorDb; }
} // namespace rs
