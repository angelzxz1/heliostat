#include "Spec.h"
#include <BinaryData.h>
#include <cmath>
#include <limits>

namespace rs
{
namespace
{
constexpr float offSpan = 0.03f;   // un extremo OFF / -inf ocupa el 3 % del recorrido (§6.2)
const double NaN = std::numeric_limits<double>::quiet_NaN();
const double Inf = std::numeric_limits<double>::infinity();

double interp (double a, double b, double t, bool logLaw) noexcept
{
    if (logLaw && a > 0.0 && b > 0.0)
        return a * std::pow (b / a, t);
    return a + (b - a) * t;
}

double inverseInterp (double a, double b, double v, bool logLaw) noexcept
{
    if (logLaw && a > 0.0 && b > 0.0 && v > 0.0)
        return std::log (v / a) / std::log (b / a);
    return b != a ? (v - a) / (b - a) : 0.0;
}

ParamSpec parseParam (const juce::var& v)
{
    ParamSpec p;
    p.id = v["id"].toString();
    p.name = v["name"].toString();
    const auto kind = v["kind"].toString();
    p.kind = kind == "knob" ? ParamKind::knob : kind == "sel" ? ParamKind::sel : ParamKind::toggle;
    p.unit = v["unit"].toString();
    const auto law = v["law"].toString();
    p.law = law == "log" ? Law::log : law == "step" ? Law::step : law == "purelog" ? Law::purelog : Law::lin;
    const auto ends = v["ends"].toString();
    p.ends = ends == "offLow" ? Ends::offLow : ends == "offHigh" ? Ends::offHigh : ends == "negInf" ? Ends::negInf : Ends::none;
    p.momentary = (bool) v.getProperty ("momentary", false);

    if (auto* s = v["scale"].getArray())
        for (int i = 0; i < juce::jmin (5, s->size()); ++i)
            p.scale[(size_t) i] = (*s)[i].isVoid() || (*s)[i].isUndefined() ? NaN : (double) (*s)[i];

    if (auto* l = v["labels"].getArray())
        for (auto& x : *l) p.labels.add (x.toString());
    if (auto* o = v["options"].getArray())
        for (auto& x : *o) p.options.add (x.toString());

    const auto& d = v["def"];
    if (p.kind == ParamKind::toggle)
        p.def = (bool) d ? 1.0f : 0.0f;
    else if (p.kind == ParamKind::sel)
        p.def = p.positionForIndex ((int) d);
    else
        p.def = (float) (double) d;
    return p;
}

RackSpec parseRack (const juce::var& v)
{
    RackSpec r;
    r.key = v["key"].toString();
    r.name = v["name"].toString();
    r.code = v["code"].toString();
    r.type = v["type"].toString();
    r.fn = v["fn"].toString();
    r.units = (int) v.getProperty ("u", 1);
    r.rackType = rackTypeFromKey (r.key);
    if (auto* ps = v["params"].getArray())
        for (auto& p : *ps) r.params.push_back (parseParam (p));
    jassert ((int) r.params.size() <= SpecRegistry::maxParamsPerRack);
    return r;
}
} // namespace

//==============================================================================
bool ParamSpec::isOffAt (float pos) const noexcept
{
    if (kind != ParamKind::knob) return false;
    switch (ends)
    {
        case Ends::offLow:
        case Ends::negInf:  return pos < offSpan - 1.0e-6;
        case Ends::offHigh: return pos > 1.0 - offSpan + 1.0e-6;
        case Ends::none:    break;
    }
    return false;
}

int ParamSpec::indexAt (float pos) const noexcept
{
    const int n = juce::jmax (2, numOptions());
    return juce::jlimit (0, n - 1, (int) std::lround (juce::jlimit (0.0f, 1.0f, pos) * (float) (n - 1)));
}

float ParamSpec::positionForIndex (int i) const noexcept
{
    const int n = juce::jmax (2, numOptions());
    return (float) juce::jlimit (0, n - 1, i) / (float) (n - 1);
}

double ParamSpec::toValue (float posIn) const noexcept
{
    const double pos = juce::jlimit (0.0, 1.0, (double) posIn);
    if (kind == ParamKind::toggle) return pos >= 0.5 ? 1.0 : 0.0;
    if (kind == ParamKind::sel)    return (double) indexAt ((float) pos);

    if (law == Law::step)
        return scale[(size_t) juce::jlimit (0, 4, (int) std::lround (pos * 4.0))];

    if (law == Law::purelog)
        return scale[0] * std::pow (scale[4] / scale[0], pos);

    const bool logLaw = law == Law::log;
    std::array<double, 5> pts = scale;
    std::array<double, 5> at { 0.0, 0.25, 0.5, 0.75, 1.0 };

    switch (ends)
    {
        case Ends::offLow:
            if (pos < offSpan - 1.0e-6) return -Inf;   // el float de la DAW puede caer justo en el borde
            pts[0] = pts[1] * 0.5; at[0] = offSpan;   // sube desde la mitad del primer valor
            break;
        case Ends::negInf:
            if (pos < offSpan - 1.0e-6) return -Inf;   // el float de la DAW puede caer justo en el borde
            pts[0] = -60.0; at[0] = offSpan;          // primer tramo -60 .. -12 dB
            break;
        case Ends::offHigh:
            if (pos > 1.0 - offSpan + 1.0e-6) return Inf;
            pts[4] = pts[3] * 2.0; at[4] = 1.0 - offSpan;  // hasta el doble del ultimo valor
            break;
        case Ends::none: break;
    }

    if (pos <= at[0]) return pts[0];
    if (pos >= at[4]) return pts[4];
    for (size_t i = 0; i < 4; ++i)
        if (pos <= at[i + 1])
            return interp (pts[i], pts[i + 1], (pos - at[i]) / (at[i + 1] - at[i]), logLaw);
    return pts[4];
}

float ParamSpec::toPosition (double value) const noexcept
{
    if (kind == ParamKind::toggle) return value >= 0.5 ? 1.0f : 0.0f;
    if (kind == ParamKind::sel)    return positionForIndex ((int) std::lround (value));

    if (law == Law::step)
    {
        int best = 0;
        for (int i = 1; i < 5; ++i)
            if (std::abs (scale[(size_t) i] - value) < std::abs (scale[(size_t) best] - value)) best = i;
        return (float) best / 4.0f;
    }
    if (law == Law::purelog)
        return (float) juce::jlimit (0.0, 1.0, std::log (juce::jmax (1.0e-9, value) / scale[0]) / std::log (scale[4] / scale[0]));

    std::array<double, 5> pts = scale;
    std::array<double, 5> at { 0.0, 0.25, 0.5, 0.75, 1.0 };
    switch (ends)
    {
        case Ends::offLow:
            if (std::isinf (value) || value <= pts[1] * 0.5 * 0.999) return 0.0f;
            pts[0] = pts[1] * 0.5; at[0] = offSpan; break;
        case Ends::negInf:
            if (std::isinf (value) || value < -60.0) return 0.0f;
            pts[0] = -60.0; at[0] = offSpan; break;
        case Ends::offHigh:
            if (std::isinf (value) || value >= pts[3] * 2.0 * 1.001) return 1.0f;
            pts[4] = pts[3] * 2.0; at[4] = 1.0 - offSpan; break;
        case Ends::none: break;
    }
    const bool increasing = pts[4] >= pts[0];
    const bool logLaw = law == Law::log;
    for (size_t i = 0; i < 4; ++i)
    {
        const double lo = pts[i], hi = pts[i + 1];
        const bool inside = increasing ? (value <= hi || i == 3) : (value >= hi || i == 3);
        if (inside)
        {
            const double t = juce::jlimit (0.0, 1.0, inverseInterp (lo, hi, value, logLaw));
            return (float) juce::jlimit (0.0, 1.0, at[i] + t * (at[i + 1] - at[i]));
        }
    }
    return 1.0f;
}

/** Numero redondeado para mostrar, sin "-0.0". */
static juce::String shown (double v, int decimals)
{
    const auto s = decimals > 0 ? juce::String (v, decimals) : juce::String (std::lround (v));
    return s.startsWithChar ('-') && s.containsOnly ("-0.") ? s.substring (1) : s;
}

// Los umbrales de decimales miran el valor ya redondeado (9995 Hz se muestra "10.0 kHz"): asi el texto que lee
// la DAW vuelve al mismo texto al escribirlo.
juce::String ParamSpec::format (float pos) const
{
    if (kind == ParamKind::toggle)
    {
        if (options.size() == 2) return options[boolAt (pos) ? 0 : 1];
        if (labels.size() == 2)  return labels[boolAt (pos) ? 0 : 1];
        return boolAt (pos) ? "ON" : "OFF";
    }
    if (kind == ParamKind::sel) return options[indexAt (pos)];

    const double v = toValue (pos);
    if (std::isinf (v)) return ends == Ends::negInf ? juce::String (juce::CharPointer_UTF8 ("-\xe2\x88\x9e dB")) : juce::String ("OFF");

    if (unit == "pan")
    {
        const int p = (int) std::lround (v);
        return p == 0 ? juce::String ("C") : (p < 0 ? "L" + juce::String (-p) : "R" + juce::String (p));
    }
    if (unit == "bal")
    {
        const int a = (int) std::lround ((1.0 - v) * 100.0);
        return juce::String (a) + " / " + juce::String (100 - a);
    }
    if (unit == "Hz")
        return v >= 999.5 ? shown (v / 1000.0, v >= 9995.0 ? 1 : 2) + " kHz" : shown (v, v < 99.95 ? 1 : 0) + " Hz";
    if (unit == "ms")
        return v >= 999.5 ? shown (v / 1000.0, 2) + " s" : shown (v, v < 0.995 ? 2 : (v < 99.95 ? 1 : 0)) + " ms";
    if (unit == "s")   return shown (v, 2) + " s";
    if (unit == "%")   return shown (v, 0) + " %";
    if (unit == ":1")  return shown (v, v < 1.95 ? 1 : 0) + ":1";
    if (unit == "dB" || unit == "dBFS")
        return (v >= 0.05 ? "+" : "") + shown (v, 1) + " " + unit;
    return shown (v, 1);
}

//==============================================================================
int RackSpec::indexOf (const juce::String& paramId) const noexcept
{
    for (size_t i = 0; i < params.size(); ++i)
        if (params[i].id == paramId) return (int) i;
    return -1;
}

const ParamSpec* RackSpec::find (const juce::String& paramId) const noexcept
{
    const int i = indexOf (paramId);
    return i >= 0 ? &params[(size_t) i] : nullptr;
}

//==============================================================================
SpecRegistry::SpecRegistry (const juce::String& jsonText)
{
    const auto root = juce::JSON::parse (jsonText);
    rackSpecs.resize ((size_t) numRackTypes);
    if (auto* rs = root["racks"].getArray())
        for (auto& r : *rs)
        {
            auto spec = parseRack (r);
            if (spec.rackType != RackType::none && (int) spec.rackType < numRackTypes)
                rackSpecs[(size_t) spec.rackType] = std::move (spec);
        }
    if (auto* rr = root["routing"].getArray())
        for (auto& r : *rr)
        {
            auto spec = parseRack (r);
            if (spec.key == "prism")   { spec.rackType = RackType::prism;   prismSpec = std::move (spec); }
            if (spec.key == "equinox") { spec.rackType = RackType::equinox; equinoxSpec = std::move (spec); }
        }
}

const SpecRegistry& SpecRegistry::get()
{
    static const SpecRegistry instance (juce::String::fromUTF8 (BinaryData::racks_json, BinaryData::racks_jsonSize));
    return instance;
}

const RackSpec& SpecRegistry::rack (RackType t) const
{
    if (t == RackType::prism) return prismSpec;
    if (t == RackType::equinox) return equinoxSpec;
    jassert ((int) t >= 0 && (int) t < numRackTypes);
    return rackSpecs[(size_t) juce::jlimit (0, numRackTypes - 1, (int) t)];
}

const RackSpec* SpecRegistry::byKey (const juce::String& key) const
{
    if (key == "prism") return &prismSpec;
    if (key == "equinox") return &equinoxSpec;
    for (auto& r : rackSpecs)
        if (r.key == key) return &r;
    return nullptr;
}

static const char* const rackKeys[] = { "solstice", "zenith", "horizon", "corona", "twilight", "eclipse", "flare", "meridian", "aurora", "halo", "lumen", "dusk", "nebula", "pulsar", "ember", "comet", "parallax", "orbit", "nova", "gemini", "vulcan", "umbra", "nimbus", "lyra", "vega", "quasar", "sirius" };

RackType rackTypeFromKey (const juce::String& key) noexcept
{
    for (int i = 0; i < numRackTypes; ++i)
        if (key == rackKeys[i]) return (RackType) i;
    if (key == "prism") return RackType::prism;
    if (key == "equinox") return RackType::equinox;
    return RackType::none;
}

juce::String rackKey (RackType t)
{
    if (t == RackType::prism) return "prism";
    if (t == RackType::equinox) return "equinox";
    if ((int) t >= 0 && (int) t < numRackTypes) return rackKeys[(int) t];
    return {};
}
} // namespace rs
