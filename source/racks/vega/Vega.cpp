#include "Vega.h"

namespace rs
{
namespace
{
constexpr double twoPi = 2.0 * dsp::pi;
inline double princArg (double a) noexcept { return a - twoPi * std::floor ((a + dsp::pi) / twoPi); }
}

void VegaProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    const int scale = juce::jmax (1, (int) std::lround (fs / 48000.0));
    baseOrder = 10 + (scale >= 4 ? 2 : scale >= 2 ? 1 : 0);
    fftLo = std::make_unique<juce::dsp::FFT> (baseOrder);
    fftHi = std::make_unique<juce::dsp::FFT> (baseOrder + 1);
    maxSize = 1 << (baseOrder + 1);
    const size_t mb = (size_t) (maxSize / 2 + 1);
    window.assign ((size_t) maxSize, 0.0f);
    dLo = (int) std::lround (0.002 * fs) + 4;
    dRange = (int) std::lround (0.020 * fs);
    dHi = dLo + dRange;
    segLen = (int) std::lround (0.006 * fs);
    for (int c = 0; c < 2; ++c)
    {
        inFifo[c].assign ((size_t) maxSize, 0.0f);
        outFifo[c].assign ((size_t) maxSize, 0.0f);
        prevPhase[c].assign (mb, 0.0f);
        for (auto& s : synPhase[c]) s.assign (mb, 0.0f);
        dryDelay[c].prepare (juce::jmax (maxSize, dHi) + 8);
        dl[c].prepare (dHi + segLen + (int) (0.01 * fs) + 16);
    }
    monoDl.prepare (dHi + segLen + (int) (0.01 * fs) + 16);
    for (auto* v : { &work, &sum, &yv, &cep }) v->assign ((size_t) maxSize * 2, 0.0f);
    for (auto* v : { &mag, &phs, &freqInst, &envLog, &envLin }) v->assign (mb, 0.0f);
    peaks.assign (mb, 0); bounds.assign (mb + 1, 0);
    tracker.prepare (fs, 55.0); tracker.setRange (60.0, 1000.0);
    mixR.prepare (fs, 20.0); mixR.reset ((float) params.value (mix) * 0.01f);
    outR.prepare (fs, 20.0); outR.reset (dbToGain (params.value (output)));
    lvl2R.prepare (fs, 20.0);
    inMeter.prepare (fs); outMeter.prepare (fs);
    configure (params.on (hq), juce::jlimit (0, 2, params.index (mode)));
}

void VegaProcessor::configure (bool highQuality, int newMode)
{
    curHq = highQuality; curMode = newMode;
    fftOrder = baseOrder + (highQuality ? 1 : 0);
    fftSize = 1 << fftOrder;
    hop = fftSize / 4;
    numBins = fftSize / 2 + 1;
    fft = highQuality ? fftHi.get() : fftLo.get();
    for (int i = 0; i < fftSize; ++i)   // raiz de Hann periodica: analisis * sintesis = Hann, suma 2 con 75 %
        window[(size_t) i] = (float) std::sqrt (0.5 - 0.5 * std::cos (twoPi * i / fftSize));
    latency = curMode == dropMode ? dLo + dRange / 2 : fftSize;
    reset();
}

void VegaProcessor::reset()
{
    for (int c = 0; c < 2; ++c)
    {
        std::fill (inFifo[c].begin(), inFifo[c].end(), 0.0f);
        std::fill (outFifo[c].begin(), outFifo[c].end(), 0.0f);
        std::fill (prevPhase[c].begin(), prevPhase[c].end(), 0.0f);
        for (auto& s : synPhase[c]) std::fill (s.begin(), s.end(), 0.0f);
        dryDelay[c].reset(); dl[c].reset();
    }
    monoDl.reset();
    for (auto& tv : taps) for (auto& t : tv) t = Tap { (double) (dLo + dRange / 2), 0.0, 0, 1, false };
    tracker.reset();
    semisInit = false;
    lvl2R.reset ((float) params.value (level2) * 0.01f);
    idx = 0;
}

void VegaProcessor::updateTargets()
{
    // intervalos: semitonos enteros + FINE; GLIDE suaviza en el dominio de los semitonos
    const double fineSt = params.value (fine) * 0.01;
    const double target[numVoices] = { std::round (params.value (pitch)) + fineSt, std::round (params.value (voice2)) + fineSt };
    const double formTarget = params.value (formant);
    const double hopSec = (double) hop / fs, gl = params.value (glide) * 0.001;
    const double a = gl <= 0.0 ? 1.0 : 1.0 - std::exp (-hopSec / gl);
    if (! semisInit) { for (int v = 0; v < numVoices; ++v) semis[v] = target[v]; formSemis = formTarget; semisInit = true; }
    for (int v = 0; v < numVoices; ++v) { semis[v] += a * (target[v] - semis[v]); if (std::abs (target[v] - semis[v]) < 1.0e-4) semis[v] = target[v]; }
    formSemis += 0.5 * (formTarget - formSemis);
    if (std::abs (formTarget - formSemis) < 1.0e-4) formSemis = formTarget;
    lvl2R.set ((float) params.value (level2) * 0.01f);
    for (int v = 0; v < numVoices; ++v)
        for (int c = 0; c < 2; ++c)
            ratioVC[v][c] = std::pow (2.0, (semis[v] + (isWide ? (c == 0 ? -0.08 : 0.08) : 0.0)) / 12.0);
}

void VegaProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    const bool wantHq = params.on (hq);
    const int wantMode = juce::jlimit (0, 2, params.index (mode));
    if (wantHq != curHq || wantMode != curMode) configure (wantHq, wantMode);   // cambia la latencia: el host la vuelve a leer
    isWide = params.on (wide);
    inMeter.process (io, n);
    mixR.set ((float) params.value (mix) * 0.01f);
    outR.set (dbToGain (params.value (output)));
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    const bool drop = curMode == dropMode;

    for (int i = 0; i < n; ++i)
    {
        if (idx == 0) updateTargets();
        const float m = mixR.next(), g = outR.next(), l2 = lvl2R.next();
        const float xs[2] = { dsp::sanitize (ch[0][i]), dsp::sanitize (ch[1][i]) };
        const float mono = 0.5f * (xs[0] + xs[1]);
        if (drop) monoDl.push (mono); else tracker.push (mono);
        for (int c = 0; c < 2; ++c)
        {
            const float x = xs[c];
            const float dry = dryDelay[c].process (x, latency);
            float wet;
            if (drop)
            {
                dl[c].push (x);
                wet = dropSample (0, c, ratioVC[0][c]);
                if (l2 > 1.0e-4f || lvl2R.smoothing()) wet += l2 * dropSample (1, c, ratioVC[1][c]);
            }
            else
            {
                inFifo[c][(size_t) (fftSize - hop + idx)] = x;
                wet = outFifo[c][(size_t) idx];
            }
            ch[c][i] = dsp::sanitize ((dry + m * (wet - dry)) * g);
        }
        if (++idx == hop) { if (! drop) processFrame(); idx = 0; }
    }
    outMeter.process (io, n);
}

//==============================================================================
// DROP: lectura a otra velocidad con empalmes por correlacion
double VegaProcessor::bestSplice (double d, bool down) const noexcept
{
    const int di = (int) std::lround (d);
    const int jMin = (int) (0.4 * dRange), jMax = dRange;
    auto corr = [&] (int j, int step) {
        const int dn = down ? di - j : di + j;
        double ab = 0, aa = 0, bb = 0;
        for (int i = 0; i < segLen; i += step)
        {
            const float a = monoDl.read (di + i), b = monoDl.read (dn + i);
            ab += a * b; aa += a * a; bb += b * b;
        }
        return aa * bb > 1.0e-18 ? ab / std::sqrt (aa * bb) : -2.0;
    };
    int best = (int) (0.7 * dRange); double bestC = -1.5;
    for (int j = jMin; j <= jMax; j += 2) { const double c = corr (j, 2); if (c > bestC) { bestC = c; best = j; } }
    if (bestC <= -1.5) return down ? d - 0.7 * dRange : d + 0.7 * dRange;   // silencio: cualquier punto sirve
    const int b0 = best;
    bestC = -2.0;
    for (int j = juce::jmax (jMin, b0 - 2); j <= juce::jmin (jMax, b0 + 2); ++j) { const double c = corr (j, 1); if (c > bestC) { bestC = c; best = j; } }
    // salto fraccionario (parabola sobre la correlacion): un salto entero desafina un poco cada empalme
    double jump = best;
    if (best > jMin && best < jMax)
    {
        const double cm = corr (best - 1, 1), cp = corr (best + 1, 1), den = cm - 2.0 * bestC + cp;
        if (den < -1.0e-12) jump += juce::jlimit (-0.5, 0.5, 0.5 * (cm - cp) / den);
    }
    return down ? d - jump : d + jump;
}

float VegaProcessor::dropSample (int v, int c, double r) noexcept
{
    Tap& t = taps[v][c];
    const double maxD = (double) (dl[c].capacity() - 4);
    t.d = juce::jlimit (1.0, maxD, t.d + (1.0 - r));
    if (! t.xf)
    {
        const bool down = r < 1.0, up = r > 1.0;
        if ((down && t.d > dHi) || (up && t.d < dLo))
        {
            const double dn = bestSplice (t.d, down);
            const double jump = std::abs (dn - t.d);
            t.dOld = t.d; t.d = dn; t.xf = true; t.xfPos = 0;
            t.xfLen = juce::jlimit (32, (int) (0.006 * fs), (int) (0.5 * jump / juce::jmax (1.0e-3, std::abs (1.0 - r))));
        }
    }
    float y = dl[c].readHermite ((float) t.d);
    if (t.xf)
    {
        t.dOld = juce::jlimit (1.0, maxD, t.dOld + (1.0 - r));
        const float w = 0.5f - 0.5f * std::cos ((float) dsp::pi * (float) t.xfPos / (float) t.xfLen);
        y = dl[c].readHermite ((float) t.dOld) * (1.0f - w) + y * w;
        if (++t.xfPos >= t.xfLen) t.xf = false;
    }
    return y;
}

//==============================================================================
// VOICE / ROBOT: vocoder de fase
void VegaProcessor::analyse (int c)
{
    for (int i = 0; i < fftSize; ++i) work[(size_t) i] = inFifo[c][(size_t) i] * window[(size_t) i];
    std::fill (work.begin() + fftSize, work.begin() + 2 * fftSize, 0.0f);
    fft->performRealOnlyForwardTransform (work.data(), true);
    maxMag = 0;
    const double binW = twoPi / fftSize;
    for (int k = 0; k < numBins; ++k)
    {
        const float re = work[(size_t) (2 * k)], im = work[(size_t) (2 * k + 1)];
        const float a = std::sqrt (re * re + im * im);
        const float ph = std::atan2 (im, re);
        mag[(size_t) k] = a; phs[(size_t) k] = ph;
        maxMag = juce::jmax (maxMag, a);
        const double dev = princArg ((double) ph - prevPhase[c][(size_t) k] - binW * k * hop);
        freqInst[(size_t) k] = (float) (binW * k + dev / hop);   // rad / muestra
        prevPhase[c][(size_t) k] = ph;
    }
}

// "True envelope": cepstrum suavizado que se repite subiendo hasta tocar los picos de los armonicos.
// El corte del cepstrum es media periodo de la nota detectada (sin nota: 1.5 ms).
void VegaProcessor::spectralEnvelope()
{
    const float per = tracker.period();
    const int nc = juce::jlimit (8, fftSize / 4, per > 0 ? juce::jlimit ((int) std::lround (0.0006 * fs), (int) std::lround (0.004 * fs), (int) std::lround (0.5 * per))
                                                         : (int) std::lround (0.0015 * fs));
    for (int k = 0; k < numBins; ++k) envLog[(size_t) k] = std::log (mag[(size_t) k] + 1.0e-9f);
    constexpr int iterations = 4;
    for (int it = 0; it < iterations; ++it)
    {
        for (int k = 0; k < numBins; ++k) { cep[(size_t) (2 * k)] = envLog[(size_t) k]; cep[(size_t) (2 * k + 1)] = 0.0f; }
        fft->performRealOnlyInverseTransform (cep.data());
        for (int i = nc; i <= fftSize - nc; ++i) cep[(size_t) i] = 0.0f;
        std::fill (cep.begin() + fftSize, cep.begin() + 2 * fftSize, 0.0f);
        fft->performRealOnlyForwardTransform (cep.data(), true);
        if (it + 1 < iterations)
            for (int k = 0; k < numBins; ++k) envLog[(size_t) k] = juce::jmax (envLog[(size_t) k], cep[(size_t) (2 * k)]);
    }
    for (int k = 0; k < numBins; ++k) envLin[(size_t) k] = std::exp (juce::jlimit (-40.0f, 20.0f, cep[(size_t) (2 * k)]));
    // por debajo de la fundamental no hay envolvente medible: se sostiene la de la fundamental
    if (per > 0)
    {
        const int k0 = (int) std::lround (fftSize / per);
        if (k0 > 1 && k0 < numBins) for (int k = 0; k < k0; ++k) envLin[(size_t) k] = envLin[(size_t) k0];
    }
}

void VegaProcessor::synthVoice (int c, int v, double ratio, double fRatio, bool envNeeded, float gain)
{
    auto& sp = synPhase[c][v];
    // identidad: la voz es la entrada tal cual
    if (curMode == voiceMode && std::abs (ratio - 1.0) < 1.0e-7 && std::abs (fRatio - 1.0) < 1.0e-7)
    {
        for (int k = 0; k < numBins; ++k)
        {
            sum[(size_t) (2 * k)] += gain * work[(size_t) (2 * k)];
            sum[(size_t) (2 * k + 1)] += gain * work[(size_t) (2 * k + 1)];
            sp[(size_t) k] = phs[(size_t) k];
        }
        return;
    }

    std::fill (yv.begin(), yv.begin() + 2 * numBins, 0.0f);
    // picos y limites de sus regiones (el valle entre dos picos)
    const float th = juce::jmax (1.0e-7f, maxMag * 1.0e-4f);
    int np = 0;
    for (int k = 1; k < numBins - 1; ++k)
        if (mag[(size_t) k] > th && mag[(size_t) k] > mag[(size_t) k - 1] && mag[(size_t) k] >= mag[(size_t) k + 1]) peaks[(size_t) np++] = k;
    if (np > 0)
    {
        bounds[0] = 0;
        for (int i = 0; i + 1 < np; ++i)
        {
            int b = peaks[(size_t) i] + 1;
            for (int k = b; k <= peaks[(size_t) i + 1]; ++k) if (mag[(size_t) k] < mag[(size_t) b]) b = k;
            bounds[(size_t) i + 1] = b;
        }
        bounds[(size_t) np] = numBins;

        const float envTop = envLin[(size_t) numBins - 1];
        auto envAt = [&] (double kf) {
            if (kf >= numBins - 1) return envTop;
            const int k0 = (int) kf; const float f = (float) (kf - k0);
            return envLin[(size_t) k0] + f * (envLin[(size_t) k0 + 1] - envLin[(size_t) k0]);
        };
        for (int i = 0; i < np; ++i)
        {
            const int p = peaks[(size_t) i];
            const int q = (int) std::lround (p * ratio);
            if (q < 1 || q >= numBins - 1) continue;
            const int shiftBins = q - p;
            const double ph = princArg ((double) sp[(size_t) q] + hop * freqInst[(size_t) p] * ratio);
            const double rot = ph - phs[(size_t) p];
            const float cr = (float) std::cos (rot), sr = (float) std::sin (rot);
            for (int k = bounds[(size_t) i]; k < bounds[(size_t) i + 1]; ++k)
            {
                const int ko = k + shiftBins;
                if (ko < 0 || ko >= numBins) continue;
                float re = work[(size_t) (2 * k)], im = work[(size_t) (2 * k + 1)];
                if (envNeeded)
                {
                    const float ge = juce::jmin (32.0f, envAt (ko / fRatio) / juce::jmax (1.0e-12f, envLin[(size_t) k]));
                    re *= ge; im *= ge;
                }
                yv[(size_t) (2 * ko)] += re * cr - im * sr;
                yv[(size_t) (2 * ko + 1)] += re * sr + im * cr;
            }
        }
    }
    for (int k = 0; k < numBins; ++k)
    {
        float& re = yv[(size_t) (2 * k)];
        float& im = yv[(size_t) (2 * k + 1)];
        if (curMode == robotMode) { re = std::sqrt (re * re + im * im); im = 0.0f; }   // fases a cero: cada cuadro es un pulso
        if (re != 0.0f || im != 0.0f) sp[(size_t) k] = std::atan2 (im, re);
        sum[(size_t) (2 * k)] += gain * re;
        sum[(size_t) (2 * k + 1)] += gain * im;
    }
}

void VegaProcessor::processFrame()
{
    const bool keepF = params.on (keep);
    const double fShift = std::pow (2.0, formSemis / 12.0);
    const bool envNeeded = keepF || std::abs (formSemis) > 1.0e-4;
    const float l2 = lvl2R.cur;

    for (int c = 0; c < 2; ++c)
    {
        analyse (c);
        std::fill (sum.begin(), sum.begin() + 2 * fftSize, 0.0f);
        bool envDone = false;
        for (int v = 0; v < numVoices; ++v)
        {
            const float gain = v == 0 ? 1.0f : l2;
            if (gain < 1.0e-4f) continue;
            const double ratio = ratioVC[v][c];
            const double fRatio = fShift * (keepF ? 1.0 : ratio);
            const bool identity = curMode == voiceMode && std::abs (ratio - 1.0) < 1.0e-7 && std::abs (fRatio - 1.0) < 1.0e-7;
            if (envNeeded && ! identity && ! envDone) { spectralEnvelope(); envDone = true; }
            synthVoice (c, v, ratio, fRatio, envNeeded, gain);
        }
        sum[1] = 0.0f; sum[(size_t) (2 * (numBins - 1) + 1)] = 0.0f;
        fft->performRealOnlyInverseTransform (sum.data());
        auto& o = outFifo[c];
        std::copy (o.begin() + hop, o.begin() + fftSize, o.begin());
        std::fill (o.begin() + fftSize - hop, o.begin() + fftSize, 0.0f);
        for (int i = 0; i < fftSize; ++i) o[(size_t) i] += 0.5f * sum[(size_t) i] * window[(size_t) i];
        auto& in = inFifo[c];
        std::copy (in.begin() + hop, in.begin() + fftSize, in.begin());
    }
}

void VegaProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
}
} // namespace rs
