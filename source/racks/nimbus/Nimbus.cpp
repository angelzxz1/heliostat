#include "Nimbus.h"

namespace rs
{
void NimbusProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    const int scale = juce::jmax (1, (int) std::lround (fs / 48000.0));
    fftOrder = 10 + (scale >= 4 ? 2 : scale >= 2 ? 1 : 0);
    fftSize = 1 << fftOrder;
    hop = fftSize / 4;
    numBins = fftSize / 2 + 1;
    fft = std::make_unique<juce::dsp::FFT> (fftOrder);
    window.resize ((size_t) fftSize);
    for (int i = 0; i < fftSize; ++i)   // raiz de Hann periodica: analisis * sintesis = Hann, suma 2 con 75 %
        window[(size_t) i] = (float) std::sqrt (0.5 - 0.5 * std::cos (2.0 * dsp::pi * i / fftSize));
    for (int c = 0; c < 2; ++c)
    {
        inFifo[c].assign ((size_t) fftSize, 0.0f);
        outFifo[c].assign ((size_t) fftSize, 0.0f);
        work[c].assign ((size_t) fftSize * 2, 0.0f);
        refDelay[c].prepare (fftSize + 8);
        lowCut[c].highpass (fs, 40.0, 0.7071);
    }
    noise.assign ((size_t) numBins, 0.0f);
    powSm.assign ((size_t) numBins, 0.0f);
    gainPrev.assign ((size_t) numBins, 1.0f);
    gainTmp.assign ((size_t) numBins, 1.0f);
    riseFactor = (float) std::pow (10.0, 0.3 * hop / fs);   // +3 dB por segundo (potencia)
    outR.prepare (fs, 20.0); outR.reset (dbToGain (params.value (output)));
    humDepth = -1; humHarm = -1;
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void NimbusProcessor::reset()
{
    for (int c = 0; c < 2; ++c)
    {
        std::fill (inFifo[c].begin(), inFifo[c].end(), 0.0f);
        std::fill (outFifo[c].begin(), outFifo[c].end(), 0.0f);
        refDelay[c].reset(); lowCut[c].reset();
        for (auto& h : humF[c]) h.reset();
    }
    std::fill (noise.begin(), noise.end(), 0.0f);
    std::fill (powSm.begin(), powSm.end(), 0.0f);
    std::fill (gainPrev.begin(), gainPrev.end(), 1.0f);
    noiseInit = false;
    idx = 0;
}

void NimbusProcessor::updateHum()
{
    const double depth = params.value (hum);
    const double base = params.on (hz60) ? 60.0 : 50.0;
    const int harm = (int) std::lround (params.value (harmonics));
    if (depth == humDepth && base == humBase && harm == humHarm) return;
    humDepth = depth; humBase = base; humHarm = harm;
    humCount = 0;
    if (depth < 0.5) return;
    const double A = std::pow (10.0, -depth / 40.0);
    for (int k = 1; k <= juce::jmin (harm, (int) maxHarmonics); ++k)
    {
        const double f = base * k, q = 12.0 * k;   // mismo ancho (~4 Hz) en todos los armonicos
        if (f > fs * 0.45) break;
        const double w = 2.0 * dsp::pi * f / fs, cs = std::cos (w), al = std::sin (w) / (2.0 * q);
        const double a0 = 1 + al / A;
        for (int c = 0; c < 2; ++c)
        {
            auto& h = humF[c][humCount];
            h.b0 = (1 + al * A) / a0; h.b1 = -2 * cs / a0; h.b2 = (1 - al * A) / a0;
            h.a1 = -2 * cs / a0;      h.a2 = (1 - al / A) / a0;
        }
        ++humCount;
    }
}

void NimbusProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    updateHum();
    outR.set (dbToGain (params.value (output)));
    const bool cut = params.on (lowcut), listenDelta = params.on (delta);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };

    for (int i = 0; i < n; ++i)
    {
        const float g = outR.next();
        for (int c = 0; c < 2; ++c)
        {
            const float x = ch[c][i];
            const float ref = refDelay[c].process (x, fftSize);
            double v = x;
            for (int k = 0; k < humCount; ++k) v = humF[c][k].process (v);
            float pre = (float) v;
            if (cut) pre = lowCut[c].process (pre);
            inFifo[c][(size_t) (fftSize - hop + idx)] = pre;
            const float y = outFifo[c][(size_t) idx];
            ch[c][i] = dsp::sanitize ((listenDelta ? ref - y : y) * g);
        }
        if (++idx == hop) { processFrame(); idx = 0; }
    }
    for (int c = 0; c < 2; ++c)
    {
        lowCut[c].sanitizeState();
        for (int k = 0; k < humCount; ++k) { auto& h = humF[c][k]; if (std::abs (h.z1) < 1e-30) h.z1 = 0; if (std::abs (h.z2) < 1e-30) h.z2 = 0; }
    }
    outMeter.process (io, n);
}

void NimbusProcessor::processFrame()
{
    const float redDb = (float) params.value (reduction);
    const float gMin = dbToGain (-redDb);
    const float sensPow = (float) std::pow (10.0, params.value (sens) / 10.0);
    const float sm = (float) params.value (smooth) * 0.01f;
    const bool frozen = params.on (freeze);

    for (int c = 0; c < 2; ++c)
    {
        auto& w = work[c];
        for (int i = 0; i < fftSize; ++i) w[(size_t) i] = inFifo[c][(size_t) i] * window[(size_t) i];
        std::fill (w.begin() + fftSize, w.end(), 0.0f);
        fft->performRealOnlyForwardTransform (w.data(), true);
    }

    double sumP = 0, sumGP = 0;
    const float aPow = 0.3f + 0.6f * sm;     // suavizado de la potencia (cuadros)
    for (int k = 0; k < numBins; ++k)
    {
        const size_t r = (size_t) (2 * k), im = r + 1;
        const float p = 0.5f * (work[0][r] * work[0][r] + work[0][im] * work[0][im] + work[1][r] * work[1][r] + work[1][im] * work[1][im]);
        float& ps = powSm[(size_t) k];
        ps = noiseInit ? aPow * ps + (1 - aPow) * p : p;
        float& nf = noise[(size_t) k];
        // piso = media del ruido: lo que esta cerca del piso (menos de +6 dB) lo actualiza enseguida;
        // lo que esta muy por encima (musica) solo lo deja subir despacio
        if (! frozen)
            nf = ! noiseInit ? ps : (ps < 4.0f * nf ? 0.9f * nf + 0.1f * ps : nf * riseFactor);
        float g = 1.0f;
        if (gMin < 1.0f)
        {
            const float t = nf * sensPow;
            const float sub = ps > 1.0e-20f ? 1.0f - t / ps : 0.0f;
            g = juce::jmax (gMin, std::sqrt (juce::jmax (0.0f, sub)));
        }
        gainTmp[(size_t) k] = g;
        sumP += p;
    }
    noiseInit = true;

    // SMOOTH: en frecuencia (3 bandas) y en el tiempo (la ganancia cierra despacio, abre enseguida)
    const float rel = 0.85f * sm;
    for (int k = 0; k < numBins; ++k)
    {
        float g = gainTmp[(size_t) k];
        if (sm > 0.0f)
        {
            const float lo = gainTmp[(size_t) juce::jmax (0, k - 1)], hi = gainTmp[(size_t) juce::jmin (numBins - 1, k + 1)];
            g = (1 - 0.5f * sm) * g + 0.25f * sm * (lo + hi);
            g = juce::jmax (g, gainPrev[(size_t) k] * rel + g * (1 - rel));
        }
        gainPrev[(size_t) k] = g;
        const size_t r = (size_t) (2 * k);
        for (int c = 0; c < 2; ++c) { work[c][r] *= g; work[c][r + 1] *= g; }
        const float p = 0.5f * (work[0][r] * work[0][r] + work[0][r + 1] * work[0][r + 1] + work[1][r] * work[1][r] + work[1][r + 1] * work[1][r + 1]);
        sumGP += p;
    }
    if (sumP > 1.0e-12)
    {
        const float grDb = (float) (10.0 * std::log10 (sumP / juce::jmax (1.0e-30, sumGP)));
        grMeter.push (grDb);
        lastGr.store (grDb, std::memory_order_relaxed);
    }

    for (int c = 0; c < 2; ++c)
    {
        auto& w = work[c];
        fft->performRealOnlyInverseTransform (w.data());
        auto& o = outFifo[c];
        std::copy (o.begin() + hop, o.end(), o.begin());
        std::fill (o.end() - hop, o.end(), 0.0f);
        for (int i = 0; i < fftSize; ++i) o[(size_t) i] += 0.5f * w[(size_t) i] * window[(size_t) i];
        auto& in = inFifo[c];
        std::copy (in.begin() + hop, in.end(), in.begin());
    }
}

void NimbusProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
    f.gr = grMeter.take();
}
} // namespace rs
