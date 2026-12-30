#pragma once
// Detector de altura para fuentes monofonicas (lo usan Lyra y Vega).
// YIN (de Cheveigne y Kawahara 2002) sobre la señal diezmada a ~12 kHz (ventana de 21 ms, cada 4 ms)
// y despues un refinamiento a la frecuencia completa: error tipico por debajo de 1 cent.
#include "Dsp.h"
#include <vector>

namespace rs::dsp
{
class PitchTracker
{
public:
    void prepare (double sampleRate, double lowestHz)
    {
        fs = sampleRate;
        dec = juce::jmax (1, (int) std::lround (fs / 12000.0));
        fsd = fs / dec;
        winD = (int) std::lround (0.0213 * fsd);
        tauMaxD = (int) std::ceil (fsd / lowestHz) + 2;
        hopD = juce::jmax (8, (int) std::lround (0.004 * fsd));
        dBuf.assign ((size_t) juce::nextPowerOfTwo (winD + tauMaxD + 8), 0.0f);
        fBuf.assign ((size_t) juce::nextPowerOfTwo ((winD + tauMaxD + 8) * dec + 4 * dec + 16), 0.0f);
        frame.assign ((size_t) (winD + tauMaxD + 8), 0.0f);
        diff.assign ((size_t) tauMaxD + 2, 0.0f);
        const double aaF = juce::jmin (0.4 * fsd, 3500.0);
        aa1.lowpass (fs, aaF, 0.5412); aa2.lowpass (fs, aaF, 1.3066);
        fmin = lowestHz; fmax = 1000.0;
        reset();
    }
    void reset()
    {
        aa1.reset(); aa2.reset();
        std::fill (dBuf.begin(), dBuf.end(), 0.0f);
        std::fill (fBuf.begin(), fBuf.end(), 0.0f);
        dPos = fPos = decCount = hopCount = 0;
        per = 0;
    }
    /** Rango de busqueda (Hz). fmin no puede bajar del 'lowestHz' de prepare(). */
    void setRange (double lo, double hi) noexcept { fmin = lo; fmax = hi; }

    /** Agrega una muestra (mono). Devuelve true cuando hay una estimacion nueva (cada ~4 ms). */
    bool push (float x) noexcept
    {
        fBuf[(size_t) fPos] = x; fPos = (fPos + 1) & ((int) fBuf.size() - 1);
        const float lp = aa2.process (aa1.process (x));
        if (++decCount < dec) return false;
        decCount = 0;
        dBuf[(size_t) dPos] = lp; dPos = (dPos + 1) & ((int) dBuf.size() - 1);
        if (++hopCount < hopD) return false;
        hopCount = 0;
        const float tD = yin();
        per = tD > 0 ? refine (tD * (float) dec) : 0.0f;
        aa1.sanitizeState(); aa2.sanitizeState();
        return true;
    }
    /** Periodo (muestras a la frecuencia completa) de la ultima estimacion; 0 = sin nota. */
    float period() const noexcept { return per; }
    double hopSeconds() const noexcept { return (double) hopD * dec / fs; }

private:
    float yin() noexcept
    {
        const int tauMin = juce::jmax (2, (int) std::floor (fsd / fmax));
        const int tauMax = juce::jmin (tauMaxD, (int) std::ceil (fsd / fmin));
        const int n = winD + tauMax;
        const int mask = (int) dBuf.size() - 1;
        for (int j = 0; j < n; ++j) frame[(size_t) j] = dBuf[(size_t) ((dPos - n + j) & mask)];

        double energy = 0;
        for (int j = 0; j < winD; ++j) energy += (double) frame[(size_t) j] * frame[(size_t) j];
        if (energy / winD < 1.0e-5) return 0;   // menos de -50 dBFS (rms)

        double run = 0;
        diff[0] = 1.0f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double s = 0;
            for (int j = 0; j < winD; ++j) { const double d = frame[(size_t) j] - frame[(size_t) (j + tau)]; s += d * d; }
            run += s;
            diff[(size_t) tau] = run > 0 ? (float) (s * tau / run) : 1.0f;   // diferencia normalizada acumulada
        }
        // primer minimo por debajo del umbral; si no hay, el minimo global
        constexpr float th = 0.12f;
        int best = -1; float bestV = 1e9f;
        for (int tau = tauMin; tau < tauMax; ++tau)
            if (diff[(size_t) tau] < th)
            {
                while (tau + 1 < tauMax && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
                best = tau; bestV = diff[(size_t) tau];
                break;
            }
        if (best < 0)
            for (int tau = tauMin; tau < tauMax; ++tau)
                if (diff[(size_t) tau] < bestV) { bestV = diff[(size_t) tau]; best = tau; }
        if (best < 0 || bestV > 0.3f) return 0;
        float t = (float) best;
        if (best > tauMin && best + 1 < tauMax)
        {
            const float a = diff[(size_t) best - 1], b = diff[(size_t) best], c = diff[(size_t) best + 1];
            const float den = a - 2 * b + c;
            if (std::abs (den) > 1e-9f) t += 0.5f * (a - c) / den;
        }
        return t;
    }
    // refinamiento a la frecuencia completa: funcion diferencia alrededor de la estimacion
    float refine (float tauFull) const noexcept
    {
        if (dec == 1) return tauFull;
        const int w = winD * dec;
        const int c = (int) std::lround (tauFull), lo = juce::jmax (2, c - dec - 1), hi = c + dec + 1;
        const int n = w + hi + 1;
        const int mask = (int) fBuf.size() - 1;
        if (n >= (int) fBuf.size()) return tauFull;
        auto at = [&] (int j) { return fBuf[(size_t) ((fPos - n + j) & mask)]; };
        float vals[64]; const int cnt = juce::jmin (64, hi - lo + 1);
        int bi = 0;
        for (int k = 0; k < cnt; ++k)
        {
            const int tau = lo + k;
            double s = 0;
            for (int j = 0; j < w; ++j) { const double d = at (j) - at (j + tau); s += d * d; }
            vals[k] = (float) s;
            if (vals[k] < vals[bi]) bi = k;
        }
        float t = (float) (lo + bi);
        if (bi > 0 && bi + 1 < cnt)
        {
            const float a = vals[bi - 1], b = vals[bi], cc = vals[bi + 1], den = a - 2 * b + cc;
            if (den > 1e-12f) t += 0.5f * (a - cc) / den;
        }
        return t;
    }

    double fs = 48000, fsd = 12000, fmin = 55, fmax = 1000;
    int dec = 4, decCount = 0, hopCount = 0, hopD = 48, winD = 256, tauMaxD = 220;
    Biquad aa1, aa2;
    std::vector<float> dBuf, fBuf, frame, diff;
    int dPos = 0, fPos = 0;
    float per = 0;
};
} // namespace rs::dsp
