#include "Ember.h"

namespace rs
{
namespace
{
constexpr float tubeBias = 0.25f;
const float tubeNorm = 1.0f - std::tanh (tubeBias) * std::tanh (tubeBias);   // pendiente en 0: ganancia unitaria
constexpr float autoRef = 0.1f;                                                // -20 dBFS: nivel igualado con AUTO GAIN
}

float EmberProcessor::shape (int mode, float x) noexcept
{
    switch (mode)
    {
        case tube: return (std::tanh (x + tubeBias) - std::tanh (tubeBias)) / tubeNorm;
        case iron: return x / std::sqrt (1.0f + 0.35f * x * x);   // rodilla mas abierta que tanh
        default:   return std::tanh (x);
    }
}

void EmberProcessor::prepare (double sampleRate, int block, int)
{
    fs = sampleRate;
    maxBlock = juce::jmax (1, block);
    os = std::make_unique<juce::dsp::Oversampling<float>> (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    os->initProcessing ((size_t) maxBlock);
    dryBuf.setSize (2, maxBlock);
    osLatency = (int) std::lround (os->getLatencyInSamples());
    wowCenter = juce::jmax (4, (int) std::lround (0.0015 * fs));   // 1.5 ms: deja lugar al wow en ambos sentidos
    latency = osLatency + wowCenter;
    for (int c = 0; c < 2; ++c)
    {
        wowLine[c].prepare (2 * wowCenter + 8);
        dryDelay[c].prepare (latency + 8);
        dcBlock[c].setCutoff (fs, 8.0);
        hissHp[c].setCutoff (fs, 400.0);
        ironSplit[c].setCutoff (fs * 4.0, 220.0);
    }
    driveRamp.prepare (fs, 20.0); outRamp.prepare (fs, 20.0); mixRamp.prepare (fs, 20.0);
    driveRamp.reset (dbToGain (params.value (drive)));
    outRamp.reset (1.0f);
    mixRamp.reset ((float) params.value (mix) * 0.01f);
    toneSm.prepare (fs, 40.0, 32); bumpSm.prepare (fs, 40.0, 32); hfSm.prepare (fs, 40.0, 32);
    toneSm.reset ((float) params.value (tone)); bumpSm.reset ((float) params.value (bump)); hfSm.reset ((float) params.value (hf));
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void EmberProcessor::reset()
{
    if (os) os->reset();
    for (int c = 0; c < 2; ++c)
    {
        for (auto* b : { &preEmph[c], &deEmph[c], &bumpF[c], &hfLp[c], &tiltLo[c], &tiltHi[c] }) b->reset();
        dcBlock[c].reset(); ironSplit[c].reset(); hissHp[c].reset();
        wowLine[c].reset(); dryDelay[c].reset();
    }
    lastType = -1;
}

void EmberProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    // el sobremuestreador se preparo para maxBlock: bloques mas grandes se procesan por partes
    for (int start = 0; start < n; start += maxBlock)
    {
        const int len = juce::jmin (maxBlock, n - start);
        float* part[2] = { ch[0] + start, ch[1] + start };
        processChunk (part, len);
    }
    outMeter.process (io, n);
}

void EmberProcessor::processChunk (float* const* ch, int n)
{
    const int mode = params.index (type_);
    const bool isTape = mode == tape;
    const bool useEmph = isTape && params.on (emph);
    if (mode != lastType)
    {
        // las ramas sin uso se vacian para que no arrastren estado al volver
        for (int c = 0; c < 2; ++c) { preEmph[c].reset(); deEmph[c].reset(); ironSplit[c].reset(); }
        lastType = mode;
    }
    const float driveDb = (float) params.value (drive);
    const float g = dbToGain (driveDb);
    driveRamp.set (g);
    // AUTO GAIN: a -20 dBFS la salida queda al mismo nivel que la entrada
    // (media de las dos mitades: TUBE no es simetrica)
    const float sat = 0.5f * (std::abs (shape (mode, autoRef * g)) + std::abs (shape (mode, -autoRef * g)));
    const float comp = params.on (autoGain) ? autoRef / juce::jmax (1.0e-6f, sat) : 1.0f;
    outRamp.set (comp * dbToGain (params.value (output)));
    mixRamp.set ((float) params.value (mix) * 0.01f);

    // filtros (a la frecuencia base); se recalculan una vez por bloque con valores suavizados
    const float t = toneSm.tick ((float) params.value (tone));
    const float b = bumpSm.tick ((float) params.value (bump));
    const float f = hfSm.tick ((float) params.value (hf));
    for (int c = 0; c < 2; ++c)
    {
        preEmph[c].highShelf (fs, 3000.0, 0.6, 6.0);
        deEmph[c].highShelf (fs, 3000.0, 0.6, -6.0);
        bumpF[c].peak (fs, 70.0, 0.9, b);
        hfLp[c].lowpass (fs, juce::jmin ((double) f, fs * 0.45), 0.6);
        tiltLo[c].lowShelf (fs, 1000.0, 0.5, -0.5 * t);
        tiltHi[c].highShelf (fs, 1000.0, 0.5, 0.5 * t);
    }

    // 1. entrada: drive (+ pre-enfasis en TAPE), seco guardado con la misma latencia
    for (int i = 0; i < n; ++i)
    {
        const float gd = driveRamp.next();
        for (int c = 0; c < 2; ++c)
        {
            const float x = ch[c][i];
            dryBuf.setSample (c, i, dryDelay[c].process (x, latency));
            float y = x * gd;
            if (useEmph) y = preEmph[c].process (y);
            ch[c][i] = y;
        }
    }

    // 2. no linealidad sobremuestreada 4x
    {
        juce::dsp::AudioBlock<float> block (const_cast<float**> (ch), 2, (size_t) n);
        auto up = os->processSamplesUp (block);
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            auto* x = up.getChannelPointer (c);
            for (size_t i = 0; i < up.getNumSamples(); ++i)
            {
                float v = x[i];
                if (mode == iron)
                {
                    // los graves saturan antes: el tramo bajo recibe +4 dB antes de la curva
                    const float lo = ironSplit[c].lp (v);
                    v = shape (iron, (v - lo) + 1.6f * lo) - 0.6f * shape (iron, lo);
                }
                else v = shape (mode, v);
                x[i] = v;
            }
        }
        os->processSamplesDown (block);
    }

    // 3. transporte de cinta, tono, salida y mezcla
    const double wowRate = 0.55, flutterRate = 6.3;
    const float wowDepth = isTape ? (float) params.value (wow) * 0.01f * 0.0009f * (float) fs : 0.0f;      // hasta 0.9 ms
    const float flutterDepth = isTape ? (float) params.value (flutter) * 0.01f * 0.00012f * (float) fs : 0.0f;
    const float hissGain = isTape && params.on (hiss) ? dbToGain (-66.0) : 0.0f;
    const double dWow = juce::MathConstants<double>::twoPi * wowRate / fs, dFl = juce::MathConstants<double>::twoPi * flutterRate / fs;
    const double dDrift = juce::MathConstants<double>::twoPi * 0.13 / fs;
    for (int i = 0; i < n; ++i)
    {
        wowPhase += dWow; flutterPhase += dFl; driftPhase += dDrift;
        // el wow no es una sinusoide perfecta: una deriva lenta le cambia la profundidad
        const float mod = wowDepth * (float) (std::sin (wowPhase) * (0.75 + 0.25 * std::sin (driftPhase)))
                        + flutterDepth * (float) std::sin (flutterPhase);
        const float og = outRamp.next(), mx = mixRamp.next();
        for (int c = 0; c < 2; ++c)
        {
            float y = ch[c][i];
            if (useEmph) y = deEmph[c].process (y);
            if (isTape)
            {
                y = bumpF[c].process (y);
                y = hfLp[c].process (y);
                if (hissGain > 0) y += hissGain * hissHp[c].hp (rng.nextFloat() * 2.0f - 1.0f);
            }
            if (mode == tube) y = dcBlock[c].hp (y);   // la asimetria deja continua
            wowLine[c].push (y);
            y = wowLine[c].readHermite ((float) wowCenter + mod);
            y = tiltHi[c].process (tiltLo[c].process (y)) * og;
            const float d = dryBuf.getSample (c, i);
            ch[c][i] = dsp::sanitize (d + mx * (y - d));
        }
    }
    if (wowPhase > 1.0e4) { wowPhase = std::fmod (wowPhase, juce::MathConstants<double>::twoPi); flutterPhase = std::fmod (flutterPhase, juce::MathConstants<double>::twoPi); driftPhase = std::fmod (driftPhase, juce::MathConstants<double>::twoPi); }
    for (int c = 0; c < 2; ++c)
        for (auto* bq : { &preEmph[c], &deEmph[c], &bumpF[c], &hfLp[c], &tiltLo[c], &tiltHi[c] }) bq->sanitizeState();
}

void EmberProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
}
} // namespace rs
