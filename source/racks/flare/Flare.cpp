#include "Flare.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>

#if RS_WITH_NAM
 // El remuestreador de AudioDSPTools viene de iPlug2 y espera estas dos definiciones
 #ifndef DEFAULT_BLOCK_SIZE
  #define DEFAULT_BLOCK_SIZE 512
 #endif
 namespace iplug { static constexpr double PI = 3.141592653589793238; }
 #include "NAM/dsp.h"
 #include "NAM/get_dsp.h"
 #include "ResamplingContainer/ResamplingContainer.h"
 #include <nlohmann/json.hpp>
 #include "NAM/container.h"
 #include "NAM/convnet.h"
 #include "NAM/linear.h"
 #include "NAM/lstm.h"
 #include "NAM/sequential.h"
 #include "NAM/wavenet/model.h"
 #include "NAM/wavenet/slimmable.h"

namespace
{
// Cada arquitectura de NAM se registra con un objeto estatico en su propio .cpp. Como nam_core es una
// biblioteca estatica, el enlazador descartaba esos .obj (nadie los referencia) y get_dsp fallaba con
// "No config parser registered for architecture". Tomar la direccion de cada create_config obliga a
// enlazarlos, y con ellos sus registros.
using CreateConfigFn = std::unique_ptr<nam::ModelConfig> (*) (const nlohmann::json&, double);
[[maybe_unused]] volatile CreateConfigFn namArchitectures[] = {
    &nam::wavenet::create_config, &nam::slimmable_wavenet::create_config, &nam::lstm::create_config,
    &nam::convnet::create_config, &nam::linear::create_config, &nam::container::create_config,
    &nam::sequential::create_config };
}
#endif

#if RS_WITH_NAM
using NAM_SAMPLE_T = NAM_SAMPLE;
#else
using NAM_SAMPLE_T = float;
#endif

namespace rs
{
//==============================================================================
struct NamModel
{
#if RS_WITH_NAM
    std::unique_ptr<nam::DSP> dsp;
    std::unique_ptr<::dsp::ResamplingContainer<NAM_SAMPLE, 1, 12>> resampler;
#endif
    int latency = 0;
    int maxBlock = 512;
    std::vector<NAM_SAMPLE_T> tmpIn, tmpOut;

    void process (const float* in, float* out, int n)
    {
#if RS_WITH_NAM
        for (int i = 0; i < n; ++i) tmpIn[(size_t) i] = (NAM_SAMPLE_T) in[i];
        NAM_SAMPLE_T* ip[1] = { tmpIn.data() };
        NAM_SAMPLE_T* op[1] = { tmpOut.data() };
        if (resampler != nullptr)
            resampler->ProcessBlock (ip, op, n, [this] (NAM_SAMPLE** a, NAM_SAMPLE** b, int k) { dsp->process (a, b, k); });
        else
            dsp->process (ip, op, n);
        for (int i = 0; i < n; ++i) out[i] = dsp::sanitize ((float) tmpOut[(size_t) i]);
#else
        std::copy (in, in + n, out);
#endif
    }
};

//==============================================================================
FlareProcessor::FlareProcessor() = default;

FlareProcessor::~FlareProcessor()
{
    loader.removeAllJobs (true, 5000);
    delete currentModel;
    delete fadingModel;
    delete pendingModel.exchange (nullptr);
    for (auto& r : retired) delete r.exchange (nullptr);
}

juce::String FlareProcessor::describeArchitecture (const juce::String& json)
{
    const auto v = juce::JSON::parse (json);
    const auto arch = v["architecture"].toString();
    if (arch.equalsIgnoreCase ("WaveNet"))
    {
        // tamano por canales de la primera capa (convencion del entrenador NAM)
        int ch = 0;
        if (auto* layers = v["config"]["layers"].getArray())
            if (! layers->isEmpty()) ch = (int) (*layers)[0].getProperty ("channels", 0);
        if (ch >= 16) return "standard";
        if (ch >= 12) return "lite";
        if (ch >= 8)  return "feather";
        if (ch > 0)   return "nano";
        return "wavenet";
    }
    return arch.isEmpty() ? juce::String ("nam") : arch.toLowerCase();
}

void FlareProcessor::prepare (double sampleRate, int maxBlockIn, int)
{
    fs = sampleRate;
    maxBlock = maxBlockIn;
    mono.setSize (1, maxBlock); out1.setSize (2, maxBlock); out2.setSize (1, maxBlock);
    convolution.prepare ({ fs, (juce::uint32) maxBlock, 2 });
    tightF.highpass (fs, 100.0, 0.7071);
    brightF.highShelf (fs, 2000.0, 0.7, 6.0);
    gainRamp.prepare (fs, 20.0); masterRamp.prepare (fs, 20.0);
    gainRamp.reset (1.0f); masterRamp.reset (1.0f);
    fadeLen = juce::jmax (1, (int) (0.05 * fs));
    inMeter.prepare (fs); outMeter.prepare (fs); preMeter.prepare (fs);
    // los modelos ya cargados se reinician a la nueva tasa en el hilo que llama a prepare
#if RS_WITH_NAM
    for (auto* m : { currentModel, fadingModel })
        if (m != nullptr)
        {
            m->tmpIn.resize ((size_t) maxBlock); m->tmpOut.resize ((size_t) maxBlock);
            const double mr = m->dsp->GetExpectedSampleRate();
            if (mr > 0 && std::abs (mr - fs) > 1.0)
            {
                m->resampler = std::make_unique<::dsp::ResamplingContainer<NAM_SAMPLE, 1, 12>> (mr);
                m->resampler->Reset (fs, maxBlock);
                m->dsp->Reset (mr, (int) std::ceil (maxBlock * mr / fs) + 16);
                m->latency = m->resampler->GetLatency();
            }
            else { m->resampler.reset(); m->dsp->Reset (fs, maxBlock); m->latency = 0; }
        }
#endif
    latency = currentModel != nullptr ? currentModel->latency : 0;
    reset();
}

void FlareProcessor::reset()
{
    convolution.reset();
    tightF.reset(); brightF.reset();
    for (int c = 0; c < 2; ++c) { bassF[c].reset(); midF[c].reset(); trebleF[c].reset(); presF[c].reset(); }
    gateEnv = 0; gateGain = 1; gateHold = 0;
}

void FlareProcessor::retire (NamModel* m)
{
    if (m == nullptr) return;
    for (auto& r : retired)
    {
        NamModel* expected = nullptr;
        if (r.compare_exchange_strong (expected, m)) return;
    }
    // sin hueco libre (muy improbable): se pierde la memoria antes que liberar en el hilo de audio
}

void FlareProcessor::updateAnalysis()
{
    for (auto& r : retired) delete r.exchange (nullptr);
}

void FlareProcessor::loadModel (const juce::String& json, std::function<void (bool, juce::String)> done)
{
#if RS_WITH_NAM
    const double rate = fs; const int block = maxBlock;
    loader.addJob ([this, json, done, rate, block]
    {
        auto* m = new NamModel();
        juce::String detail;
        bool ok = false;
        try
        {
            m->dsp = nam::get_dsp (nlohmann::json::parse (json.toStdString()));
            if (m->dsp != nullptr)
            {
                m->tmpIn.resize ((size_t) block); m->tmpOut.resize ((size_t) block);
                const double mr = m->dsp->GetExpectedSampleRate();
                if (mr > 0 && std::abs (mr - rate) > 1.0)
                {
                    m->resampler = std::make_unique<::dsp::ResamplingContainer<NAM_SAMPLE, 1, 12>> (mr);
                    m->resampler->Reset (rate, block);
                    m->dsp->Reset (mr, (int) std::ceil (block * mr / rate) + 16);
                    m->latency = m->resampler->GetLatency();
                }
                else m->dsp->Reset (rate, block);
                detail = describeArchitecture (json);
                ok = true;
            }
        }
        catch (const nlohmann::json::exception&) { detail = "archivo .nam ilegible"; }
        catch (const std::exception& e)
        {
            const juce::String w (e.what());
            detail = w.contains ("architecture") ? "arquitectura NAM no soportada" : "modelo NAM invalido";
            DBG ("NAM: " << w);
        }
        catch (...) { detail = "modelo NAM invalido"; }

        if (ok) delete pendingModel.exchange (m);   // si habia uno pendiente sin usar, se descarta
        else delete m;
        juce::MessageManager::callAsync ([done, ok, detail] { if (done) done (ok, detail); });
    });
#else
    juce::ignoreUnused (json);
    juce::MessageManager::callAsync ([done] { if (done) done (false, "NAM no disponible en esta compilacion"); });
#endif
}

void FlareProcessor::loadIR (const juce::MemoryBlock& wav, std::function<void (bool, juce::String)> done)
{
    // validar y medir duracion
    juce::WavAudioFormat wavFmt; juce::AiffAudioFormat aiffFmt;
    auto stream = std::make_unique<juce::MemoryInputStream> (wav, false);
    std::unique_ptr<juce::AudioFormatReader> reader (wavFmt.createReaderFor (stream.release(), true));
    if (reader == nullptr)
    {
        auto s2 = std::make_unique<juce::MemoryInputStream> (wav, false);
        reader.reset (aiffFmt.createReaderFor (s2.release(), true));
    }
    if (reader == nullptr) { if (done) done (false, "archivo de IR invalido"); return; }
    const double secs = (double) reader->lengthInSamples / reader->sampleRate;
    const int ms = (int) std::lround (juce::jmin (0.2, secs) * 1000.0);
    const bool stereo = reader->numChannels > 1;
    reader.reset();
    // recortar a 200 ms, normalizado; la convolucion carga en su propio hilo y hace el fundido
    convolution.loadImpulseResponse (wav.getData(), wav.getSize(), stereo ? juce::dsp::Convolution::Stereo::yes : juce::dsp::Convolution::Stereo::no,
                                     juce::dsp::Convolution::Trim::yes, (size_t) (0.2 * fs), juce::dsp::Convolution::Normalise::yes);
    irLoaded = true;
    if (done) done (true, juce::String (ms) + " ms");
}

void FlareProcessor::ejectModel() { ejectRequested = true; }
void FlareProcessor::ejectIR()    { irLoaded = false; }

void FlareProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    // cambio de modelo: fundido de 50 ms entre el viejo y el nuevo
    if (auto* p = pendingModel.exchange (nullptr))
    {
        retire (fadingModel);
        fadingModel = currentModel; currentModel = p; fadeLeft = fadeLen;
        latency = p->latency;
    }
    if (ejectRequested.exchange (false) && currentModel != nullptr)
    {
        retire (fadingModel);
        fadingModel = currentModel; currentModel = nullptr; fadeLeft = fadeLen;
    }

    auto* L = io.getWritePointer (0);
    auto* R = io.getWritePointer (1);
    auto* m = mono.getWritePointer (0);

    // EQ de entrada y puerta
    const bool useTight = params.on (tight), useBright = params.on (bright), useGate = params.on (gate);
    const bool modelPresent = currentModel != nullptr || fadingModel != nullptr;
    gainRamp.set (modelPresent ? dbToGain (-12.0 + 3.6 * params.value (gain)) : 1.0f);
    const float gateOpenCoef = dsp::coefForMs (1.0, fs), gateCloseCoef = dsp::coefForMs (80.0, fs), envRel = dsp::coefForMs (10.0, fs);
    const float gateThr = dbToGain (-60.0);
    for (int i = 0; i < n; ++i)
    {
        float x = 0.5f * (L[i] + R[i]);
        if (useTight)  x = tightF.process (x);
        if (useBright) x = brightF.process (x);
        if (useGate)
        {
            const float a = std::abs (x);
            gateEnv = a > gateEnv ? a : a + envRel * (gateEnv - a);
            if (gateEnv > gateThr) gateHold = (int) (0.05 * fs); else if (gateHold > 0) --gateHold;
            const float tg = gateHold > 0 ? 1.0f : 0.0f;
            gateGain = tg + (tg > gateGain ? gateOpenCoef : gateCloseCoef) * (gateGain - tg);
            x *= gateGain;
        }
        m[i] = x * gainRamp.next();
    }
    { const float* ptr[1] = { m }; preMeter.process (ptr, 1, n); }

    // modelo NAM (mono)
    auto* o1 = out1.getWritePointer (0);
    if (currentModel != nullptr) currentModel->process (m, o1, n);
    else std::copy (m, m + n, o1);
    if (fadeLeft > 0)
    {
        auto* o2 = out2.getWritePointer (0);
        if (fadingModel != nullptr) fadingModel->process (m, o2, n);
        else std::copy (m, m + n, o2);
        for (int i = 0; i < n; ++i)
        {
            const float t = fadeLeft > 0 ? (float) fadeLeft / (float) fadeLen : 0.0f;
            o1[i] = o1[i] * (1.0f - t) + o2[i] * t;
            if (fadeLeft > 0) --fadeLeft;
        }
        if (fadeLeft == 0) { retire (fadingModel); fadingModel = nullptr; }
    }

    // tone stack y presencia (5 = plano)
    auto toDb = [] (double v, double range) { return (v - 5.0) / 5.0 * range; };
    for (int c = 0; c < 1; ++c)
    {
        bassF[c].lowShelf (fs, 120.0, 0.7, toDb (params.value (bass), 12.0));
        midF[c].peak (fs, 650.0, 0.8, toDb (params.value (mid), 12.0));
        trebleF[c].highShelf (fs, 3200.0, 0.7, toDb (params.value (treble), 12.0));
        presF[c].highShelf (fs, 6000.0, 0.7, toDb (params.value (presence), 9.0));
    }
    for (int i = 0; i < n; ++i)
        o1[i] = presF[0].process (trebleF[0].process (midF[0].process (bassF[0].process (o1[i]))));

    // gabinete (IR) en estereo
    std::copy (o1, o1 + n, out1.getWritePointer (1));
    if (params.on (ir) && irLoaded)
    {
        juce::dsp::AudioBlock<float> block (out1.getArrayOfWritePointers(), 2, (size_t) n);
        convolution.process (juce::dsp::ProcessContextReplacing<float> (block));
    }

    // MASTER: -inf .. +6 dB
    const double mv = params.value (master) / 10.0;
    masterRamp.set ((float) (mv * mv * 2.0));
    for (int i = 0; i < n; ++i)
    {
        const float g = masterRamp.next();
        L[i] = dsp::sanitize (out1.getSample (0, i) * g);
        R[i] = dsp::sanitize (out1.getSample (1, i) * g);
    }
    tightF.sanitizeState(); brightF.sanitizeState();
    outMeter.process (io, n);
}

void FlareProcessor::getMeters (MeterFrame& f)
{
    fillLevels (preMeter, outMeter, f);
    // preMeter es mono: duplicar canal
    f.inPeak[1] = f.inPeak[0]; f.inRms[1] = f.inRms[0];
}
} // namespace rs
