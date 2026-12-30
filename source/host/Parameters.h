#pragma once
// Parametros que ve la DAW (INSTRUCCIONES.md §11.3): pool de 16 ranuras x 20 parametros + bypass por ranura,
// mas los parametros fijos de Prism y Equinox. El valor normalizado ES la posicion de la perilla (0..1);
// el texto y el nombre dependen del equipo que ocupa la ranura en cada momento.
#include "../core/Spec.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace rs
{
/** Que equipo ocupa cada ranura del pool (lo lee la DAW desde cualquier hilo). */
struct PoolInfo
{
    std::array<std::atomic<int>, 16> type;
    PoolInfo() { for (auto& t : type) t = (int) RackType::none; }
    const RackSpec* spec (int pool) const
    {
        const int t = type[(size_t) pool].load();
        return t >= 0 && t < numRackTypes ? &SpecRegistry::get().rack ((RackType) t) : nullptr;
    }
};

class PositionParameter final : public juce::RangedAudioParameter
{
public:
    enum class Kind { slotParam, slotBypass, fixed };

    /** Parametro del pool: ranura 'pool', indice 'index' dentro del spec del equipo. */
    PositionParameter (const juce::String& id, int pool, int index, Kind k, const PoolInfo* info);
    /** Parametro fijo (Prism / Equinox; con pool >= 0, el equipo unico de un plugin suelto). */
    PositionParameter (const juce::String& id, const RackSpec& fixedRack, int index, int pool = -1);

    float getValue() const override { return value.load(); }
    void setValue (float v) override { value.store (juce::jlimit (0.0f, 1.0f, v)); }
    float getDefaultValue() const override;
    juce::String getName (int maximumStringLength) const override;
    juce::String getLabel() const override { return {}; }
    juce::String getText (float v, int maximumStringLength) const override;
    float getValueForText (const juce::String& text) const override;
    int getNumSteps() const override;
    bool isDiscrete() const override { return kind == Kind::fixed && spec() != nullptr && spec()->kind != ParamKind::knob; }
    bool isBoolean() const override { return kind == Kind::slotBypass || (kind == Kind::fixed && spec() != nullptr && spec()->kind == ParamKind::toggle); }
    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }

    /** Puntero estable al valor (lo leen los equipos en el hilo de audio). */
    std::atomic<float>* raw() noexcept { return &value; }

    /** Cambio desde la UI o el host interno, notificando a la DAW. */
    void setFromUi (float v) { setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v)); }

    const ParamSpec* spec() const;
    const int pool, index;
    const Kind kind;

private:
    const PoolInfo* info = nullptr;
    const RackSpec* fixedRack = nullptr;
    std::atomic<float> value { 0.0f };
    juce::NormalisableRange<float> range { 0.0f, 1.0f };
};
} // namespace rs
