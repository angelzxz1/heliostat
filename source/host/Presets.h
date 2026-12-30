#pragma once
#include <juce_core/juce_core.h>

namespace rs
{
/** Presets de fabrica (INSTRUCCIONES.md §11.2) y carpeta de usuario (.rspreset = JSON del estado). */
struct PresetManager
{
    struct Entry { juce::String name; bool factory; juce::File file; };

    static juce::File userFolder();
    /** Solo pruebas: carpeta de usuario alternativa (vacia = la normal). */
    static juce::File& userFolderOverride() { static juce::File f; return f; }
    static juce::Array<Entry> list();
    static juce::String factoryJson (const juce::String& name);  // vacio si no existe
    static juce::StringArray factoryNames();
    static bool saveUser (const juce::String& name, const juce::String& json);
    static bool renameUser (const juce::String& oldName, const juce::String& newName);
    static bool removeUser (const juce::String& name);
};

/** Presets de un equipo (solo sus parametros, en unidades reales: { "id": valor }).
    Fabrica: shared/rackpresets.json (incrustado). Usuario: <carpeta de presets>/Racks/<equipo>/<NOMBRE>.rsrack */
struct RackPresetManager
{
    struct Entry { juce::String name; bool factory; juce::File file; };

    static juce::File userFolder (const juce::String& rackKey);
    static juce::Array<Entry> list (const juce::String& rackKey);
    /** Parametros del preset ({ id: valor }) o var() si no existe. */
    static juce::var load (const juce::String& rackKey, const juce::String& name);
    static bool saveUser (const juce::String& rackKey, const juce::String& name, const juce::var& params);
    static bool removeUser (const juce::String& rackKey, const juce::String& name);
};
} // namespace rs
