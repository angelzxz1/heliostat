#pragma once
#include "../../core/RackProcessor.h"
#include <juce_dsp/juce_dsp.h>
#include <memory>

namespace rs
{
/** Modelo NAM cargado y listo para el hilo de audio (con remuestreo si su tasa difiere de la del host). */
struct NamModel;

struct FlareFileInfo
{
    juce::String label;     // nombre en mayusculas (editable)
    juce::String fileName;
    juce::String detail;    // arquitectura NAM (standard/lite/feather/nano) o duracion de la IR
    bool loaded = false;
};

/** Flare FL-2 — preamp de guitarra: NAM + IR de gabinete. INSTRUCCIONES.md §7.7 */
class FlareProcessor final : public RackProcessor
{
public:
    enum P { gain, master, bass, mid, treble, presence, meter, gate, bright, ir, tight, power, meterMode };

    FlareProcessor();
    ~FlareProcessor() override;

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return latency.load(); }
    double getTailSeconds() const override { return 0.2; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::flare; }
    void updateAnalysis() override;   // libera modelos retirados (hilo de mensajes)

    /** Carga en segundo plano. 'json' = contenido del .nam. Devuelve la arquitectura o un error (via callback en el hilo de mensajes). */
    void loadModel (const juce::String& json, std::function<void (bool ok, juce::String detail)> done);
    void loadIR (const juce::MemoryBlock& wavData, std::function<void (bool ok, juce::String detail)> done);
    void ejectModel();
    void ejectIR();
    bool hasModel() const noexcept { return currentModel != nullptr || pendingModel.load() != nullptr; }

    static juce::String describeArchitecture (const juce::String& json);

private:
    double fs = 48000;
    int maxBlock = 512;
    std::atomic<int> latency { 0 };

    NamModel* currentModel = nullptr;           // propiedad del hilo de audio
    NamModel* fadingModel = nullptr;            // modelo saliente durante el fundido de 50 ms
    std::atomic<NamModel*> pendingModel { nullptr };
    std::atomic<NamModel*> retired[4] {};       // para liberar fuera del hilo de audio
    std::atomic<bool> ejectRequested { false };
    int fadeLeft = 0, fadeLen = 1;

    juce::dsp::Convolution convolution;
    std::atomic<bool> irLoaded { false };
    juce::ThreadPool loader { 1 };

    dsp::Biquad tightF, brightF, bassF[2], midF[2], trebleF[2], presF[2];
    float gateEnv = 0, gateGain = 1; int gateHold = 0;
    juce::AudioBuffer<float> mono, out1, out2;
    dsp::Ramp gainRamp, masterRamp;
    dsp::LevelMeter inMeter, outMeter, preMeter;

    void retire (NamModel* m);
};
} // namespace rs
