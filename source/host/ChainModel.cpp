#include "ChainModel.h"

namespace rs
{
juce::String segName (Seg s)
{
    switch (s)
    {
        case Seg::pre:   return "pre";
        case Seg::a:     return "a";
        case Seg::b:     return "b";
        case Seg::post:  return "post";
        case Seg::split: return "split";
        case Seg::mix:   return "mix";
    }
    return {};
}

std::optional<Seg> segFromName (const juce::String& s)
{
    if (s == "pre") return Seg::pre;
    if (s == "a") return Seg::a;
    if (s == "b") return Seg::b;
    if (s == "post") return Seg::post;
    if (s == "split") return Seg::split;
    if (s == "mix") return Seg::mix;
    return std::nullopt;
}

int ChainModel::totalRacks() const noexcept
{
    int n = 0;
    for (auto& s : segs) n += (int) s.size();
    return n;
}

int ChainModel::countInChain() const noexcept
{
    return (int) (seg (Seg::pre).size() + seg (Seg::a).size() + seg (Seg::post).size() + (split ? seg (Seg::b).size() : 0));
}

bool ChainModel::canInsertInto (Seg s) const noexcept
{
    if (atLimit()) return false;
    if (s == Seg::a || s == Seg::b) return (int) seg (s).size() < maxPerPath;
    return s == Seg::pre || s == Seg::post;
}

int ChainModel::allocatePool() const noexcept
{
    std::array<bool, poolSize> used {};
    for (auto& s : segs)
        for (auto& x : s)
            if (x.pool >= 0 && x.pool < poolSize) used[(size_t) x.pool] = true;
    for (int i = 0; i < poolSize; ++i)
        if (! used[(size_t) i]) return i;
    return -1;
}

juce::String ChainModel::newId()
{
    for (;;)
    {
        auto id = "s" + juce::String (nextIdCounter++);
        if (find (id) == nullptr) return id;
    }
}

const Slot* ChainModel::insertAt (RackType t, Seg s, int index)
{
    if (s == Seg::split || s == Seg::mix || ! canInsertInto (s)) return nullptr;
    const int pool = allocatePool();
    if (pool < 0) return nullptr;
    auto& v = seg (s);
    index = juce::jlimit (0, (int) v.size(), index);
    Slot slot;
    slot.id = newId();
    slot.type = t;
    slot.pool = pool;
    v.insert (v.begin() + index, slot);
    sel = Selection { s, index };
    return &v[(size_t) index];
}

const Slot* ChainModel::insertFromLibrary (RackType t)
{
    validateSelection();
    Seg s = Seg::post;
    int i = (int) seg (Seg::post).size();               // sin seleccion: al final de SALIDA
    if (sel.has_value())
    {
        if (sel->seg == Seg::mix)        { s = Seg::post; i = 0; }   // MIX: inicio de SALIDA
        else if (sel->seg == Seg::split) { s = Seg::a;    i = 0; }   // SPLIT: inicio del CAMINO A
        else                             { s = sel->seg;  i = sel->index + 1; }
    }
    return insertAt (t, s, i);
}

std::optional<std::pair<Seg, int>> ChainModel::locate (const juce::String& id) const
{
    for (int s = 0; s < 4; ++s)
        for (int i = 0; i < (int) segs[(size_t) s].size(); ++i)
            if (segs[(size_t) s][(size_t) i].id == id) return std::make_pair ((Seg) s, i);
    return std::nullopt;
}

const Slot* ChainModel::find (const juce::String& id) const
{
    if (auto l = locate (id)) return &seg (l->first)[(size_t) l->second];
    return nullptr;
}

Slot* ChainModel::find (const juce::String& id)
{
    if (auto l = locate (id)) return &seg (l->first)[(size_t) l->second];
    return nullptr;
}

const Slot* ChainModel::selectedSlot() const
{
    if (! sel.has_value() || sel->seg == Seg::split || sel->seg == Seg::mix) return nullptr;
    const auto& v = seg (sel->seg);
    return sel->index >= 0 && sel->index < (int) v.size() ? &v[(size_t) sel->index] : nullptr;
}

bool ChainModel::remove (const juce::String& id)
{
    auto l = locate (id);
    if (! l.has_value()) return false;
    auto& v = seg (l->first);
    v.erase (v.begin() + l->second);
    // la seleccion pasa al anterior del mismo segmento (o al que quede en la posicion 1)
    if (sel.has_value() && sel->seg == l->first)
    {
        if (sel->index == l->second)       sel->index = juce::jmax (0, l->second - 1);
        else if (sel->index > l->second)   sel->index -= 1;
    }
    validateSelection();
    return true;
}

bool ChainModel::move (const juce::String& id, Seg to, int index)
{
    auto l = locate (id);
    if (! l.has_value() || to == Seg::split || to == Seg::mix) return false;
    const auto [from, fromIdx] = *l;
    if ((to == Seg::a || to == Seg::b) && from != to && (int) seg (to).size() >= maxPerPath) return false;
    Slot slot = seg (from)[(size_t) fromIdx];
    seg (from).erase (seg (from).begin() + fromIdx);
    if (from == to && index > fromIdx) --index;   // el indice de destino se dio contando el propio cuadro
    auto& v = seg (to);
    index = juce::jlimit (0, (int) v.size(), index);
    v.insert (v.begin() + index, slot);
    sel = Selection { to, index };
    return true;
}

const Slot* ChainModel::duplicate (const juce::String& id)
{
    auto l = locate (id);
    if (! l.has_value()) return nullptr;
    const Slot src = seg (l->first)[(size_t) l->second];
    if (! canInsertInto (l->first)) return nullptr;
    auto* created = insertAt (src.type, l->first, l->second + 1);
    if (created != nullptr)
    {
        auto* c = find (created->id);
        c->amp = src.amp; c->ir = src.ir;
        c->rackPreset = src.rackPreset; c->rackPresetDirty = src.rackPresetDirty;
    }
    return created;
}

void ChainModel::setSplit (bool on)
{
    split = on;
    validateSelection();
}

void ChainModel::select (std::optional<Selection> s)
{
    sel = s;
    validateSelection();
}

void ChainModel::validateSelection()
{
    if (sel.has_value())
    {
        const bool node = sel->seg == Seg::split || sel->seg == Seg::mix;
        if (node && ! split) sel = Selection { Seg::pre, 0 };   // SPLIT/MIX sin split: ENTRADA posicion 1
        else if (node) return;
    }
    auto valid = [this] (const Selection& s)
    {
        if (s.seg == Seg::b && ! split) return false;
        const auto& v = seg (s.seg);
        return s.index >= 0 && s.index < (int) v.size();
    };
    if (sel.has_value() && valid (*sel)) return;
    sel.reset();
    for (Seg s : { Seg::pre, Seg::a, Seg::b, Seg::post })
    {
        if (s == Seg::b && ! split) continue;
        if (! seg (s).empty()) { sel = Selection { s, 0 }; return; }
    }
}

void ChainModel::clear()
{
    for (auto& s : segs) s.clear();
    split = false;
    sel.reset();
    nextIdCounter = 1;
}
} // namespace rs
