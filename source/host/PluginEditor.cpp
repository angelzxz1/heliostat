#include "PluginEditor.h"
#include "Language.h"
#include <WebUIData.h>

namespace rs
{
namespace
{
const char* mimeFor (const juce::String& name)
{
    if (name.endsWithIgnoreCase (".html")) return "text/html";
    if (name.endsWithIgnoreCase (".js"))   return "text/javascript";
    if (name.endsWithIgnoreCase (".css"))  return "text/css";
    if (name.endsWithIgnoreCase (".woff2")) return "font/woff2";
    if (name.endsWithIgnoreCase (".woff")) return "font/woff";
    if (name.endsWithIgnoreCase (".ttf"))  return "font/ttf";
    if (name.endsWithIgnoreCase (".svg"))  return "image/svg+xml";
    if (name.endsWithIgnoreCase (".json")) return "application/json";
    if (name.endsWithIgnoreCase (".png"))  return "image/png";
    return "application/octet-stream";
}
}

RackSuiteEditor::RackSuiteEditor (RackSuiteProcessor& p)
    : AudioProcessorEditor (p),
      designW (p.isUnit() ? 1600 + 2 * unitMargin : 1600),
      designH (p.isUnit() ? unitBar + 148 * p.unitSpec()->units + 2 * unitMargin : 920),
      proc (p)
{
    const auto options = makeOptions();
    if (! juce::WebBrowserComponent::areOptionsSupported (options)) showMissingRuntime();
    else
    {
        web = std::make_unique<juce::WebBrowserComponent> (options);
        addAndMakeVisible (*web);
    }

    const auto devUrl = juce::SystemStats::getEnvironmentVariable ("RACKSUITE_DEV_URL", {});
    if (web == nullptr) {}
    else if (devUrl.isNotEmpty()) web->goToURL (devUrl);                       // servidor de Vite (recarga en caliente)
    else web->goToURL (juce::WebBrowserComponent::getResourceProviderRoot());

    constrainer.setFixedAspectRatio ((double) designW / designH);
    constrainer.setSizeLimits (juce::roundToInt (designW * minScale()), juce::roundToInt (designH * minScale()),
                               juce::roundToInt (designW * maxScale()), juce::roundToInt (designH * maxScale()));
    setConstrainer (&constrainer);
    setResizable (true, true);
    const float s = juce::jlimit (minScale(), maxScale(), proc.getUiScale());
    setSize (juce::roundToInt (designW * s), juce::roundToInt (designH * s));

    std::weak_ptr<int> w = alive;
    proc.onStructureChanged = [this, w]
    {
        juce::MessageManager::callAsync ([this, w] { if (! w.expired()) sendState(); });
    };
    startTimerHz (30);
}

RackSuiteEditor::~RackSuiteEditor()
{
    proc.onStructureChanged = nullptr;
    stopTimer();
}

void RackSuiteEditor::paint (juce::Graphics& g) { g.fillAll (juce::Colour (0xff141413)); }
void RackSuiteEditor::resized()
{
    if (web != nullptr) web->setBounds (getLocalBounds());
    auto r = getLocalBounds().withSizeKeepingCentre (juce::jmin (getWidth() - 40, 620), 120);
    missingText.setBounds (r.removeFromTop (84));
    missingLink.setBounds (r);
}

/** Sin instalador nadie garantiza el runtime de WebView2: sin el, se explica que falta en vez de una ventana vacia. */
void RackSuiteEditor::showMissingRuntime()
{
    missingText.setText (juce::String::fromUTF8 ("Heliostat necesita Microsoft Edge WebView2 para mostrar su interfaz.\nInstálalo (es gratis) y vuelve a abrir esta ventana.\n\nHeliostat needs Microsoft Edge WebView2 to show its interface."), juce::dontSendNotification);
    missingText.setJustificationType (juce::Justification::centred);
    missingText.setColour (juce::Label::textColourId, juce::Colour (0xffe2ded4));
    missingLink.setButtonText ("developer.microsoft.com/microsoft-edge/webview2");
    missingLink.setURL (juce::URL ("https://developer.microsoft.com/microsoft-edge/webview2/#download-section"));
    addAndMakeVisible (missingText);
    addAndMakeVisible (missingLink);
}

std::optional<juce::WebBrowserComponent::Resource> RackSuiteEditor::getResource (const juce::String& url)
{
    auto path = url.fromFirstOccurrenceOf ("/", false, false);   // url empieza con "/"
    if (url == "/" || path.isEmpty()) path = "index.html";
    path = path.upToFirstOccurrenceOf ("?", false, false);
    const auto fileName = path.fromLastOccurrenceOf ("/", false, false);
    for (int i = 0; i < WebUIData::namedResourceListSize; ++i)
    {
        if (fileName == WebUIData::getNamedResourceOriginalFilename (WebUIData::namedResourceList[i]))
        {
            int size = 0;
            const char* data = WebUIData::getNamedResource (WebUIData::namedResourceList[i], size);
            std::vector<std::byte> bytes ((size_t) size);
            std::memcpy (bytes.data(), data, (size_t) size);
            return juce::WebBrowserComponent::Resource { std::move (bytes), mimeFor (fileName) };
        }
    }
    return std::nullopt;
}

juce::WebBrowserComponent::Options RackSuiteEditor::makeOptions()
{
    using WBC = juce::WebBrowserComponent;
    auto ok = [] (WBC::NativeFunctionCompletion& c, juce::var v) { c (std::move (v)); };

    auto opts = WBC::Options {}
        .withBackend (WBC::Options::Backend::webview2)
        .withWinWebView2Options (WBC::Options::WinWebView2 {}
                                     .withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("HeliostatWebView2"))
                                     .withBackgroundColour (juce::Colour (0xff141413))
                                     .withStatusBarDisabled())
        .withNativeIntegrationEnabled()
        .withKeepPageLoadedWhenBrowserIsHidden()
        .withInitialisationData ("rsUnit", proc.isUnit() ? proc.unitSpec()->key : juce::String())
        .withInitialisationData ("rsLang", language::get())
        .withResourceProvider ([this] (const juce::String& url) { return getResource (url); })
        .withNativeFunction ("rsReady", [this, ok] (const juce::Array<juce::var>&, WBC::NativeFunctionCompletion c)
        {
            pageReady = true;
            proc.collectParamChanges();   // a partir de aqui solo se envian diferencias
            auto* o = new juce::DynamicObject();
            o->setProperty ("state", proc.describeState());
            o->setProperty ("params", proc.allParamValues());
            ok (c, o);
        })
        .withNativeFunction ("rsParam", [this, ok] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion c)
        {
            if (a.size() >= 3) proc.setParamFromUi (a[0], (int) a[1], (float) (double) a[2]);
            ok (c, {});
        })
        .withNativeFunction ("rsGesture", [this, ok] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion c)
        {
            if (a.size() >= 3) proc.gestureFromUi (a[0], (int) a[1], (bool) a[2]);
            ok (c, {});
        })
        .withNativeFunction ("rsChain", [this, ok] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion c)
        {
            juce::Array<juce::var> rest; for (int i = 1; i < a.size(); ++i) rest.add (a[i]);
            ok (c, proc.chainOp (a.isEmpty() ? juce::String() : a[0].toString(), rest));
        })
        .withNativeFunction ("rsPreset", [this, ok] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion c)
        {
            juce::Array<juce::var> rest; for (int i = 1; i < a.size(); ++i) rest.add (a[i]);
            ok (c, proc.presetOp (a.isEmpty() ? juce::String() : a[0].toString(), rest));
        })
        .withNativeFunction ("rsRackPreset", [this, ok] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion c)
        {
            juce::Array<juce::var> rest; for (int i = 1; i < a.size(); ++i) rest.add (a[i]);
            ok (c, proc.rackPresetOp (a.isEmpty() ? juce::String() : a[0].toString(), rest));
        })
        .withNativeFunction ("rsHistory", [this, ok] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion c)
        {
            ok (c, proc.historyOp (a.isEmpty() ? juce::String() : a[0].toString()));
        })
        .withNativeFunction ("rsFlare", [this] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion c)
        {
            juce::Array<juce::var> rest; for (int i = 1; i < a.size(); ++i) rest.add (a[i]);
            auto shared = std::make_shared<WBC::NativeFunctionCompletion> (std::move (c));
            proc.flareOp (a.isEmpty() ? juce::String() : a[0].toString(), rest, [shared] (juce::var v) { (*shared) (std::move (v)); });
        })
        .withNativeFunction ("rsUi", [this, ok] (const juce::Array<juce::var>& a, WBC::NativeFunctionCompletion c)
        {
            if (a.size() >= 2 && a[0].toString() == "scale")
            {
                const float s = juce::jlimit (minScale(), maxScale(), (float) (double) a[1]);
                proc.setUiScale (s);
                setSize (juce::roundToInt (designW * s), juce::roundToInt (designH * s));
            }
            else if (a.size() >= 2 && a[0].toString() == "vuRef")
                proc.setVuRef ((float) (double) a[1]);
            else if (a.size() >= 2 && a[0].toString() == "lang")
            {
                language::set (a[1].toString());
                if (proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone) language::applyToStandalone (getTopLevelComponent());
            }
            ok (c, {});
        });
    return opts;
}

void RackSuiteEditor::sendState()
{
    if (pageReady) web->emitEventIfBrowserIsVisible ("rsState", proc.describeState());
}

void RackSuiteEditor::timerCallback()
{
    if (! windowTranslated && isShowing())   // la ventana del Standalone ya existe
    {
        windowTranslated = true;
        if (proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone) language::applyToStandalone (getTopLevelComponent());
    }
    if (! pageReady) return;
    if (auto changes = proc.collectParamChanges(); ! changes.isVoid())
        web->emitEventIfBrowserIsVisible ("rsParams", changes);
    web->emitEventIfBrowserIsVisible ("rsMeters", proc.collectMeters (true));
    // la escala la puede cambiar la DAW al redimensionar
    if (++frame % 15 == 0)
        proc.setUiScale ((float) getWidth() / (float) designW);
}
} // namespace rs
