#include "Parameters.h"

namespace rs
{
PositionParameter::PositionParameter (const juce::String& id, int p, int i, Kind k, const PoolInfo* inf)
    : juce::RangedAudioParameter (juce::ParameterID { id, 1 }, id), pool (p), index (i), kind (k), info (inf)
{
}

PositionParameter::PositionParameter (const juce::String& id, const RackSpec& r, int i, int p)
    : juce::RangedAudioParameter (juce::ParameterID { id, 1 }, id), pool (p), index (i), kind (Kind::fixed), fixedRack (&r)
{
    value = r.params[(size_t) i].def;
}

const ParamSpec* PositionParameter::spec() const
{
    if (kind == Kind::fixed) return &fixedRack->params[(size_t) index];
    if (kind == Kind::slotBypass || info == nullptr) return nullptr;
    if (auto* r = info->spec (pool))
        if (index < (int) r->params.size()) return &r->params[(size_t) index];
    return nullptr;
}

float PositionParameter::getDefaultValue() const
{
    if (auto* s = spec()) return s->def;
    return 0.0f;
}

juce::String PositionParameter::getName (int maxLen) const
{
    juce::String n;
    const auto num = juce::String (pool + 1).paddedLeft ('0', 2);
    if (kind == Kind::fixed)
        n = (pool >= 0 ? juce::String() : fixedRack->name + " ") + fixedRack->params[(size_t) index].name;
    else if (kind == Kind::slotBypass && info == nullptr)
        n = "BYPASS";   // plugin suelto
    else if (kind == Kind::slotBypass)
    {
        auto* r = info->spec (pool);
        n = num + " " + (r != nullptr ? r->name : juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94"))) + " BYPASS";
    }
    else
    {
        auto* r = info->spec (pool);
        if (r != nullptr && index < (int) r->params.size())
            n = num + " " + r->name + juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 ")) + r->params[(size_t) index].name;
        else
            n = num + juce::String (juce::CharPointer_UTF8 (" \xe2\x80\x94 P")) + juce::String (index + 1);
    }
    return n.substring (0, maxLen);
}

juce::String PositionParameter::getText (float v, int maxLen) const
{
    if (kind == Kind::slotBypass) return v >= 0.5f ? "BYPASS" : "ON";
    if (auto* s = spec()) return s->format (v).substring (0, maxLen);
    return juce::String (v, 2);
}

float PositionParameter::getValueForText (const juce::String& text) const
{
    if (kind == Kind::slotBypass) return text.containsIgnoreCase ("byp") || text == "1" ? 1.0f : 0.0f;
    if (auto* s = spec())
    {
        if (s->kind == ParamKind::sel)
        {
            const int i = s->options.indexOf (text.trim(), true);
            return i >= 0 ? s->positionForIndex (i) : s->def;
        }
        if (s->kind == ParamKind::toggle)
            return text.equalsIgnoreCase ("on") || text == "1" || text.trim().equalsIgnoreCase (s->format (1.0f)) ? 1.0f : 0.0f;
        if (text.containsIgnoreCase ("off")) return s->ends == Ends::offHigh ? 1.0f : 0.0f;
        auto t = text.trim();
        if (s->ends == Ends::negInf && (t.containsIgnoreCase ("inf") || t.containsChar (0x221e))) return 0.0f;
        double v = t.getDoubleValue();
        if (s->unit == "pan")   // "L50", "C", "R50" o un numero con signo
        {
            const double side = t.trimCharactersAtStart ("LRlr ").getDoubleValue();
            if (t.startsWithIgnoreCase ("L")) v = -side;
            else if (t.startsWithIgnoreCase ("R")) v = side;
            return s->toPosition (v);
        }
        if (s->unit == "bal") return s->toPosition (1.0 - v / 100.0);   // "60 / 40": porcentaje de A
        if (t.endsWithIgnoreCase ("khz") || t.endsWithIgnoreCase ("k")) v *= 1000.0;
        if (s->unit == "ms" && t.endsWithIgnoreCase (" s")) v *= 1000.0;
        return s->toPosition (v);
    }
    return text.getFloatValue();
}

int PositionParameter::getNumSteps() const
{
    if (kind == Kind::slotBypass) return 2;
    if (kind == Kind::fixed)
        if (auto* s = spec())
        {
            if (s->kind == ParamKind::toggle) return 2;
            if (s->kind == ParamKind::sel) return s->numOptions();
        }
    return juce::AudioProcessor::getDefaultNumParameterSteps();
}
} // namespace rs
