#pragma once
#include "../core/RackProcessor.h"

namespace rs
{
enum class SplitMode { full = 0, band = 1, lr = 2, ms = 3 };

/** Crossover Linkwitz-Riley de fase coherente: LR2 (12), LR4 (24), LR8 (48 dB/oct). */
class LRCrossover
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset() { for (auto& c : lp) for (auto& b : c) b.reset(); for (auto& c : hp) for (auto& b : c) b.reset(); }
    void setup (double freq, int slopeIndex);
    /** x -> (low, high). Con LR2 la banda alta va invertida para que la suma sea plana. */
    inline void process (int ch, float x, float& low, float& high) noexcept
    {
        float l = x, h = x;
        for (int i = 0; i < sections; ++i) { l = lp[ch][i].process (l); h = hp[ch][i].process (h); }
        low = l; high = invertHigh ? -h : h;
    }
    void sanitize() { for (auto& c : lp) for (auto& b : c) b.sanitizeState(); for (auto& c : hp) for (auto& b : c) b.sanitizeState(); }

private:
    double fs = 48000;
    int sections = 2;
    bool invertHigh = false;
    dsp::Biquad lp[2][4], hp[2][4];
};

/** Prism PR-2 — splitter A/B (nodo SPLIT). INSTRUCCIONES.md §8 */
class PrismProcessor final : public RackProcessor
{
public:
    enum P { mode, swap, freq, slope, trim, sendA, sendB, phaseA, phaseB, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>&, int, const ProcessContext&) override {}
    void split (const juce::AudioBuffer<float>& in, juce::AudioBuffer<float>& a, juce::AudioBuffer<float>& b, int n);
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::prism; }
    SplitMode currentMode() const noexcept { return (SplitMode) params.index (mode); }

private:
    double fs = 48000;
    LRCrossover xo;
    dsp::Smooth freqSm;
    int lastSlope = -1;
    dsp::Ramp trimR, gA, gB;
    dsp::LevelMeter inMeter;
};

/** Equinox EX-2 — mezclador A/B (nodo MIX). INSTRUCCIONES.md §9 */
class EquinoxProcessor final : public RackProcessor
{
public:
    enum P { balance, levelA, levelB, panA, panB, alignA, alignB, phaseA, phaseB, muteA, muteB, soloA, soloB, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>&, int, const ProcessContext&) override {}
    void mix (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, juce::AudioBuffer<float>& out, int n, SplitMode decode);
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::equinox; }

    /** Ganancia efectiva de cada camino (para los cables del patchbay). */
    static void pathGains (const ParamBlock& p, float& ga, float& gb) noexcept;

private:
    double fs = 48000;
    dsp::DelayLine delayA[2], delayB[2];
    dsp::Ramp gainA, gainB, panAL, panAR, panBL, panBR, phA, phB;
    dsp::Smooth alignASm, alignBSm;
    dsp::LevelMeter outMeter;
};
} // namespace rs
