#pragma once
#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>

namespace rs
{
/** La interfaz es una pagina web (ui/) dentro de un WebBrowserComponent (INSTRUCCIONES.md §3.1).
    Protocolo: funciones nativas rs* (pagina -> C++) y eventos rsState / rsParams / rsMeters (C++ -> pagina). */
class RackSuiteEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RackSuiteEditor (RackSuiteProcessor&);
    ~RackSuiteEditor() override;

    void resized() override;
    void paint (juce::Graphics&) override;

    /** Tamano del diseno a escala 1. Un plugin suelto: barra + el equipo (1600 x 148 por U) con su margen (igual que ui/src/unit.ts). */
    const int designW, designH;
    static constexpr int unitBar = 48, unitMargin = 24;

private:
    void timerCallback() override;
    void sendState();
    juce::WebBrowserComponent::Options makeOptions();
    std::optional<juce::WebBrowserComponent::Resource> getResource (const juce::String& url);

    RackSuiteProcessor& proc;
    void showMissingRuntime();
    float minScale() const noexcept { return proc.isUnit() ? 0.4f : 0.375f; }
    float maxScale() const noexcept { return proc.isUnit() ? 1.5f : 2.0f; }
    std::unique_ptr<juce::WebBrowserComponent> web;
    juce::Label missingText;
    juce::HyperlinkButton missingLink;
    juce::ComponentBoundsConstrainer constrainer;
    bool pageReady = false, windowTranslated = false;
    int frame = 0;
    std::shared_ptr<int> alive = std::make_shared<int> (0);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackSuiteEditor)
};
} // namespace rs
