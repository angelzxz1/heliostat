#pragma once
#include "../../core/RackProcessor.h"

namespace rs
{
/** Meridian MR-1 — afinador cromatico (YIN). INSTRUCCIONES.md §7.8
    El audio solo decide MUTE/THRU; la deteccion corre fuera del hilo de audio sobre una senal diezmada. */
class MeridianProcessor final : public RackProcessor
{
public:
    enum P { cal, mode, mute, thru, power, meterMode };

    void prepare (double sampleRate, int maxBlock, int numChannels) override;
    void process (juce::AudioBuffer<float>& io, int numSamples, const ProcessContext& ctx) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void getMeters (MeterFrame&) override;
    RackType type() const override { return RackType::meridian; }
    void updateAnalysis() override;

    /** Detecta la frecuencia fundamental (Hz) en un bloque mono, 0 si no hay tono estable. Publica para pruebas. */
    static float detectPitch (const float* x, int n, double rate, float minHz, float maxHz, std::vector<float>& scratch);

private:
    double fs = 48000, dsRate = 12000;
    int decim = 4, decimCount = 0;
    float decimAcc = 0;
    dsp::Biquad aa[2];
    juce::AbstractFifo fifo { 16384 };
    std::vector<float> fifoBuf, window, scratch;
    int windowFill = 0;
    dsp::Ramp outRamp;
    // resultado de la deteccion (hilo de mensajes)
    float freq = 0, cents = 0, shownCents = 0; int note = -1; bool valid = false; int silentFrames = 0;
    dsp::LevelMeter inMeter, outMeter;
};
} // namespace rs
