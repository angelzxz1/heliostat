#pragma once
#include "../../core/RackProcessor.h"
#include "../../core/Svf.h"
#include "../../core/Analyzer.h"

namespace rs
{
/** Pulsar PS-8 — EQ dinamico de 8 bandas (3U, pantalla tactil). Fase minima, latencia 0.
    Cada banda: ON, TYPE (campana, shelves, cortes de 6-96 dB/oct, notch, pasabanda, tilt), FREQ,
    GAIN, Q, SLOPE, PLACE (estereo, L, R, mid, side) y dinamica: con DYN RANGE distinto de 0 la
    ganancia se mueve hasta RANGE dB cuando el nivel en la banda supera DYN THRESH.
    Filtros de estado variable (Svf.h): coeficientes cada 16 muestras, sin chasquidos al automatizar. */
class PulsarProcessor final : public RackProcessor
{
public:
    static constexpr int numBands = 8, maxStages = 8;
    enum Field { fOn, fType, fFreq, fGain, fQ, fSlope, fPlace, fRange, fThresh, fields };
    enum Global { output = numBands * fields, analyzer, power };
    enum Type { bell, lowShelf, highShelf, lowCut, highCut, notch, bandPass, tilt };
    enum Place { stereo, left, right, mid, side };
    static constexpr int bandParam (int b, Field f) noexcept { return b * fields + f; }

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::pulsar; }

private:
    struct Band
    {
        dsp::SvfCoefs coefs[maxStages];
        dsp::SvfState state[2][maxStages];
        dsp::OnePoleTpt onePole[2];
        dsp::SvfCoefs detC;
        dsp::SvfState det[2];
        dsp::Smooth freqSm, gainSm, qSm;
        int stages = 1;
        bool useOnePole = false;
        float env = 0, delta = 0;
        bool wasOn = false;
        void reset() noexcept
        {
            for (auto& s : state) for (auto& x : s) x.reset();
            for (auto& o : onePole) o.reset();
            for (auto& d : det) d.reset();
            env = delta = 0;
        }
    };

    double fs = 48000;
    Band bands[numBands];
    dsp::Ramp outRamp;
    dsp::LevelMeter inMeter, outMeter;
    std::atomic<float> bandDelta[numBands] {};
    dsp::SpectrumAnalyzer preSpec, postSpec;
    std::atomic<int> analyzerMode { 3 };

    void updateBand (int b, int type, int slope);
    float processBand (Band& bd, int type, float x, int c) noexcept;
};
} // namespace rs
