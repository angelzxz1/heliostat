#pragma once
#include "Presets.h"
#include <juce_gui_basics/juce_gui_basics.h>

/** Idioma de la interfaz: "en" o "es". Un solo ajuste por usuario, compartido por Heliostat y los plugins sueltos.
    Los textos de la pagina estan en ui/src/texts.ts; aqui solo los que dibuja JUCE (menu y ajustes de audio del Standalone). */
namespace rs::language
{
inline juce::File file() { return PresetManager::userFolder().getChildFile ("language.txt"); }

/** Lo elegido en el menu de ajustes; la primera vez, el idioma de Windows (espanol si es espanol, si no ingles). */
inline juce::String get()
{
    const auto saved = file().loadFileAsString().trim();
    if (saved == "en" || saved == "es") return saved;
    return juce::SystemStats::getDisplayLanguage().startsWithIgnoreCase ("es") ? "es" : "en";
}
inline bool isSpanish() { return get() == "es"; }
inline void set (const juce::String& l) { if (l == "en" || l == "es") file().replaceWithText (l); }

/** Textos de JUCE en el Standalone. Los de la ventana (los cuatro primeros) no pasan por TRANS: se cambian en los componentes. */
inline const juce::StringPairArray& juceSpanish()
{
    static const juce::StringPairArray t = []
    {
        juce::StringPairArray a (false);
        auto add = [&a] (const char* en, const char* es) { a.set (en, juce::String::fromUTF8 (es)); };
        add ("Options", "Opciones");
        add ("Audio input is muted to avoid feedback loop", "La entrada de audio está silenciada para evitar acoples");
        add ("Settings...", "Ajustes...");
        add ("Unmute Input", "Activar entrada");
        add ("Audio/MIDI Settings...", "Ajustes de audio/MIDI...");
        add ("Audio/MIDI Settings", "Ajustes de audio/MIDI");
        add ("Save current state...", "Guardar el estado actual...");
        add ("Save current state", "Guardar el estado actual");
        add ("Load a saved state...", "Cargar un estado guardado...");
        add ("Load a saved state", "Cargar un estado guardado");
        add ("Reset to default state", "Volver al estado inicial");
        add ("Error whilst saving", "Error al guardar");
        add ("Couldn't write to the specified file!", "No se pudo escribir en ese archivo.");
        add ("Error whilst loading", "Error al cargar");
        add ("Couldn't read from the specified file!", "No se pudo leer ese archivo.");
        add ("Feedback Loop:", "Acoples:");
        add ("Mute audio input", "Silenciar la entrada de audio");
        add ("(no audio input channels found)", "(no hay canales de entrada)");
        add ("(no audio output channels found)", "(no hay canales de salida)");
        add ("Active MIDI inputs:", "Entradas MIDI activas:");
        add ("Active input channels:", "Canales de entrada activos:");
        add ("Active output channels:", "Canales de salida activos:");
        add ("Audio buffer size:", "Tamaño del búfer:");
        add ("Audio device type:", "Tipo de dispositivo:");
        add ("Control Panel", "Panel de control");
        add ("Device:", "Dispositivo:");
        add ("Error when trying to open audio device!", "No se pudo abrir el dispositivo de audio");
        add ("Input:", "Entrada:");
        add ("Output:", "Salida:");
        add ("MIDI Output:", "Salida MIDI:");
        add ("No MIDI inputs available", "No hay entradas MIDI");
        add ("OK", "Aceptar");
        add ("Opens the device's own control panel", "Abre el panel de control del dispositivo");
        add ("Plays a test tone", "Reproduce un tono de prueba");
        add ("Reset Device", "Reiniciar dispositivo");
        add ("Sample rate:", "Frecuencia de muestreo:");
        add ("Show advanced settings...", "Mostrar ajustes avanzados...");
        add ("Test", "Probar");
        add ("none", "ninguno");
        return a;
    }();
    return t;
}

/** Aplica el idioma a los textos de JUCE. Solo en el Standalone: dentro de una DAW la ventana es de la DAW. */
inline void applyToStandalone (juce::Component* window)
{
    const bool es = isSpanish();
    const auto& t = juceSpanish();
    if (es)
    {
        juce::String map ("language: Spanish\ncountries: es\n\n");
        for (auto& k : t.getAllKeys()) map << k.quoted() << " = " << t[k].quoted() << "\n";
        juce::LocalisedStrings::setCurrentMappings (new juce::LocalisedStrings (map, false));
    }
    else juce::LocalisedStrings::setCurrentMappings (nullptr);

    auto translate = [&] (const juce::String& s) -> juce::String
    {
        if (es) return t.containsKey (s) ? t[s] : s;
        const int i = t.getAllValues().indexOf (s);
        return i >= 0 ? t.getAllKeys()[i] : s;
    };
    std::function<void (juce::Component*)> walk = [&] (juce::Component* c)
    {
        if (auto* b = dynamic_cast<juce::TextButton*> (c)) b->setButtonText (translate (b->getButtonText()));
        else if (auto* l = dynamic_cast<juce::Label*> (c)) l->setText (translate (l->getText()), juce::dontSendNotification);
        for (auto* k : c->getChildren()) walk (k);
    };
    if (window != nullptr) walk (window);
}
} // namespace rs::language
