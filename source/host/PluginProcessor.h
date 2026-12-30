#pragma once
#include "ChainEngine.h"
#include "ChainModel.h"
#include "Parameters.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <map>

namespace rs
{
class RackSuiteProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    /** Sin argumento: Heliostat (patchbay con 16 ranuras). Con un equipo: plugin suelto con ese unico equipo. */
    explicit RackSuiteProcessor (RackType unit = RackType::none);
    ~RackSuiteProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return isUnit() ? bypassParams[0] : nullptr; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return tail.load(); }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return presetName; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Operaciones de la UI (hilo de mensajes)
    juce::var chainOp (const juce::String& op, const juce::Array<juce::var>& args);
    juce::var presetOp (const juce::String& op, const juce::Array<juce::var>& args);
    void flareOp (const juce::String& op, const juce::Array<juce::var>& args, std::function<void (juce::var)> done);
    /** Presets de un equipo: list | load | save | delete (args: id del slot, nombre). */
    juce::var rackPresetOp (const juce::String& op, const juce::Array<juce::var>& args);
    /** Historial: undo | redo. */
    juce::var historyOp (const juce::String& op);
    void setParamFromUi (const juce::var& target, int index, float value);
    void gestureFromUi (const juce::var& target, int index, bool begin);

    juce::var describeState() const;        // estructura para la UI
    juce::var allParamValues() const;       // todos los valores {clave: posicion}
    juce::var collectParamChanges();        // solo los que cambiaron desde la ultima llamada
    juce::var collectMeters (bool includeSelected);
    float getUiScale() const noexcept { return uiScale; }
    void setUiScale (float s) { uiScale = s; }
    void setVuRef (float v) { vuRef = v; }

    bool isUnit() const noexcept { return unitType != RackType::none; }
    const RackSpec* unitSpec() const { return isUnit() ? &SpecRegistry::get().rack (unitType) : nullptr; }

    std::function<void()> onStructureChanged;   // el editor reenvia el estado a la pagina

    PositionParameter* paramFor (const juce::var& target, int index) const;

    // Estado serializado (INSTRUCCIONES.md §11.1)
    juce::String toJson (bool includeUi = true) const;
    bool loadJson (const juce::String& json, bool keepUi = false);

    const ChainModel& getModel() const noexcept { return model; }
    ChainEngine& getEngine() noexcept { return engine; }

private:
    static BusesProperties makeBuses (RackType unit);
    juce::var unitState (const juce::var& v) const;   // deja en el estado solo el equipo del plugin suelto
    void timerCallback() override;
    void structureChanged (bool markDirty = true);
    void resetPoolToDefaults (int pool, RackType t);
    void loadFlareFiles (const Slot& s, bool amp = true, bool ir = true);

    // Historial (deshacer / rehacer). Instantaneas del estado completo sin la UI; los archivos de
    // Flare se guardan por referencia a fileCache para no duplicar megas en cada paso.
    enum class FileMode { embed, cache };
    juce::String toJsonImpl (bool includeUi, FileMode mode) const;
    juce::String snapshot() const { return toJsonImpl (false, FileMode::cache); }
    void commitHistory();
    void syncHistory() { historyCurrent = snapshot(); }   // cambio que no merece un paso (guardar, renombrar)
    void resetHistory();
    void markUiEdit();
    juce::StringArray undoStack, redoStack;
    juce::String historyCurrent;
    bool uiEditPending = false, restoring = false;
    juce::uint32 lastUiEdit = 0;
    int activeGestures = 0;
    mutable std::map<juce::String, juce::MemoryBlock> fileCache;
    static constexpr int maxHistory = 100;

    const RackType unitType;
    std::vector<std::unique_ptr<PositionParameter>> hiddenParams;   // plugin suelto: los que la DAW no ve
    PoolInfo poolInfo;
    std::array<std::array<PositionParameter*, SpecRegistry::maxParamsPerRack>, ChainModel::poolSize> poolParams {};
    std::array<PositionParameter*, ChainModel::poolSize> bypassParams {};
    std::array<PositionParameter*, SpecRegistry::maxParamsPerRack> prismParams {}, equinoxParams {};
    PoolParams rawParams;
    std::vector<PositionParameter*> allParams;
    std::vector<float> lastSent;

    ChainModel model;
    ChainEngine engine;
    juce::String presetName { "INIT" };
    bool dirty = false;
    float uiScale = 1.0f;
    float vuRef = -18.0f;   // 0 VU = -18 dBFS RMS (INSTRUCCIONES.md §10)
    std::atomic<double> tail { 0.0 };
    std::atomic<float> cpuLoad { 0.0f };

    // entrada / salida como en un equipo de rack: como se usa la entrada y si la salida se suma a mono
public:
    enum InMode { inStereo, inMono, inLeft, inRight, numInModes };
    enum OutMode { outStereo, outMono, numOutModes };
    static const char* const inModeNames[numInModes];
    static const char* const outModeNames[numOutModes];
    int getInMode() const noexcept { return inMode.load(); }
    int getOutMode() const noexcept { return outMode.load(); }
private:
    std::atomic<int> inMode { inStereo }, outMode { outStereo };
    std::atomic<bool> ioLayoutChanged { false };
    void numChannelsChanged() override { ioLayoutChanged = true; }   // la DAW cambio mono/estereo
    double cpuAccum = 0, cpuTime = 0;
    double sampleRate = 48000;
    int blockSize = 512;
    juce::AudioBuffer<float> scBuffer, workBuffer;
    juce::CriticalSection stateLock;
    std::shared_ptr<int> aliveToken = std::make_shared<int> (0);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackSuiteProcessor)
};
} // namespace rs
