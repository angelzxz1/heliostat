#include "Zenith.h"

namespace rs
{
void ZenithProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    look = juce::jmax (8, (int) std::lround (0.0015 * fs));
    // retardo del audio: ventana de lookahead + latencia del detector de true peak
    latency = look - 1 + dsp::TruePeak::latency();
    for (int c = 0; c < 2; ++c)
    {
        audioDelay[c].prepare (latency + 8);
        peakDelay[c].prepare (dsp::TruePeak::latency() + 8);
        holdBuf[c].assign ((size_t) look, 1.0f);
        boxBuf[c].assign ((size_t) look, 1.0f);
    }
    inRamp.prepare (fs, 20.0); ceilRamp.prepare (fs, 20.0);
    inRamp.reset (dbToGain (params.value (input)));
    ceilRamp.reset (dbToGain (params.value (ceiling)));
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void ZenithProcessor::reset()
{
    for (int c = 0; c < 2; ++c)
    {
        tp[c].reset(); audioDelay[c].reset(); peakDelay[c].reset();
        std::fill (holdBuf[c].begin(), holdBuf[c].end(), 1.0f);
        std::fill (boxBuf[c].begin(), boxBuf[c].end(), 1.0f);
        boxSum[c] = look; relState[c] = 1.0f;
    }
    holdPos = boxPos = 0; grAvg = 0;
}

void ZenithProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    inRamp.set (dbToGain (params.value (input)));
    ceilRamp.set (dbToGain (params.value (ceiling)));
    const bool usetp = params.on (truePk), linked = params.on (link), autoR = params.on (autoRel), dith = params.on (dither);
    float relCoef = dsp::coefForMs (params.value (release), fs);
    if (autoR) // release automatico: mas lento cuanto mas sostenida es la reduccion
        relCoef = dsp::coefForMs (juce::jmap (juce::jlimit (0.0f, 1.0f, grAvg / 6.0f), 20.0f, 400.0f), fs);
    const float grAvgCoef = dsp::coefForMs (300.0, fs);
    const float lsb = 1.0f / 8388608.0f; // 24 bits

    float blockGr = 0, blockOut = 0;
    for (int i = 0; i < n; ++i)
    {
        const float gIn = inRamp.next(), ceil = ceilRamp.next();
        float target[2];
        for (int c = 0; c < 2; ++c)
        {
            const float x = ch[c][i] * gIn;
            ch[c][i] = x;
            const float tpk = tp[c].process (x);                                 // pico entre muestras (latencia fija)
            const float spk = std::abs (peakDelay[c].process (x, dsp::TruePeak::latency()));
            const float pk = usetp ? juce::jmax (tpk, spk) : spk;
            target[c] = pk > ceil ? ceil / pk : 1.0f;
        }
        if (linked) target[0] = target[1] = juce::jmin (target[0], target[1]);

        for (int c = 0; c < 2; ++c)
        {
            // min-hold sobre la ventana de lookahead
            holdBuf[c][(size_t) holdPos] = target[c];
            float h = 1.0f;
            for (float v : holdBuf[c]) h = juce::jmin (h, v);
            // release exponencial (nunca por encima del hold)
            relState[c] = h < relState[c] ? h : h + relCoef * (relState[c] - h);
            // filtro de caja de la misma longitud: garantiza que no hay sobrepaso
            boxSum[c] += relState[c] - boxBuf[c][(size_t) boxPos];
            boxBuf[c][(size_t) boxPos] = relState[c];
            const float g = (float) (boxSum[c] / look);

            float y = audioDelay[c].process (ch[c][i], latency) * g;
            if (dith)
            {
                y += (rng.nextFloat() - rng.nextFloat()) * lsb;  // TPDF
                y = std::round (y / lsb) * lsb;
            }
            y = juce::jlimit (-ceil, ceil, y);  // seguridad final
            ch[c][i] = dsp::sanitize (y);
            const float gr = (float) -dsp::LevelMeter::gainToDbF (g);
            blockGr = juce::jmax (blockGr, gr);
            blockOut = juce::jmax (blockOut, std::abs (y));
        }
        holdPos = (holdPos + 1) % look;
        boxPos = (boxPos + 1) % look;
        grAvg = blockGr + grAvgCoef * (grAvg - blockGr);
    }
    // recalibrar la suma del filtro de caja (deriva numerica)
    for (int c = 0; c < 2; ++c) { double s = 0; for (float v : boxBuf[c]) s += v; boxSum[c] = s; }
    grMeter.push (blockGr);
    outMeter.process (io, n);
}

void ZenithProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
    f.gr = grMeter.take();
    f.extra[0] = juce::jmax (f.outPeak[0], f.outPeak[1]); // medidor de salida de 24 LEDs
}
} // namespace rs
