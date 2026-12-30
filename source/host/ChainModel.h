#pragma once
// Modelo de la cadena (INSTRUCCIONES.md §4): segmentos, seleccion, insercion, quitar, mover, split.
// Puro (sin audio): se usa en el hilo de mensajes y en las pruebas.
#include "../core/Spec.h"
#include <array>
#include <optional>
#include <vector>

namespace rs
{
enum class Seg { pre = 0, a = 1, b = 2, post = 3, split = 4, mix = 5 };

juce::String segName (Seg s);
std::optional<Seg> segFromName (const juce::String& s);

struct FileRef
{
    juce::String label, fileName, detail, path;
    juce::MemoryBlock data;      // contenido incrustado (para compartir presets)
    bool empty() const noexcept { return fileName.isEmpty() && data.isEmpty(); }
};

struct Slot
{
    juce::String id;
    RackType type = RackType::none;
    int pool = -1;               // ranura del pool de automatizacion (sigue al rack al moverlo)
    FileRef amp, ir;             // solo Flare
    juce::String rackPreset;     // ultimo preset de equipo cargado ("" = ninguno)
    bool rackPresetDirty = false; // se movio algo despues de cargarlo
};

struct Selection
{
    Seg seg = Seg::pre;
    int index = 0;
    bool operator== (const Selection& o) const noexcept { return seg == o.seg && index == o.index; }
};

class ChainModel
{
public:
    static constexpr int maxRacks = 16;
    static constexpr int maxPerPath = 8;
    static constexpr int poolSize = 16;

    std::array<std::vector<Slot>, 4> segs;
    bool split = false;
    std::optional<Selection> sel;

    std::vector<Slot>& seg (Seg s) { return segs[(size_t) s]; }
    const std::vector<Slot>& seg (Seg s) const { return segs[(size_t) s]; }

    int totalRacks() const noexcept;         // todos, incluido B oculto (ocupan ranuras del pool)
    int countInChain() const noexcept;       // "N RACKS EN CADENA": pre + a + post (+ b si split)
    bool canInsertInto (Seg s) const noexcept;
    bool atLimit() const noexcept { return totalRacks() >= maxRacks; }

    /** Clic en la biblioteca: despues del seleccionado (reglas §4.3). Devuelve el slot creado o nullptr. */
    const Slot* insertFromLibrary (RackType t);
    /** Arrastre: en un segmento y posicion concretos. */
    const Slot* insertAt (RackType t, Seg s, int index);
    bool remove (const juce::String& id);
    bool move (const juce::String& id, Seg s, int index);
    const Slot* duplicate (const juce::String& id);
    void setSplit (bool on);
    void select (std::optional<Selection> s);
    void validateSelection();

    const Slot* find (const juce::String& id) const;
    Slot* find (const juce::String& id);
    std::optional<std::pair<Seg, int>> locate (const juce::String& id) const;
    const Slot* selectedSlot() const;

    int allocatePool() const noexcept;
    juce::String newId();
    void clear();

    int nextIdCounter = 1;
};
} // namespace rs
