#pragma once
// Utilidades DSP compartidas: filtros, detectores, lineas de retardo, medicion. Sin asignaciones en process().
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <vector>

namespace rs::dsp
{
constexpr double pi = 3.14159265358979323846;

inline float sanitize (float x) noexcept
{
    // NaN / Inf no se propagan; denormales a cero
    if (! std::isfinite (x)) return 0.0f;
    return std::abs (x) < 1.0e-20f ? 0.0f : x;
}

inline float coefForMs (double ms, double sampleRate) noexcept
{
    return ms <= 0.0 ? 0.0f : (float) std::exp (-1.0 / (0.001 * ms * sampleRate));
}

//==============================================================================
/** Biquad RBJ en forma directa transpuesta II, un canal. */
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;

    inline float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0; }
    void sanitizeState() noexcept { z1 = sanitize (z1); z2 = sanitize (z2); }

    void setIdentity() noexcept { b0 = 1; b1 = b2 = a1 = a2 = 0; }

    void set (double B0, double B1, double B2, double A0, double A1, double A2) noexcept
    {
        b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
        a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
    }

    void lowpass (double fs, double f, double q) noexcept
    {
        f = juce::jlimit (5.0, fs * 0.49, f);
        const double w = 2 * pi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass (double fs, double f, double q) noexcept
    {
        f = juce::jlimit (5.0, fs * 0.49, f);
        const double w = 2 * pi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bandpass (double fs, double f, double q) noexcept
    {
        f = juce::jlimit (5.0, fs * 0.49, f);
        const double w = 2 * pi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void allpass (double fs, double f, double q) noexcept
    {
        f = juce::jlimit (5.0, fs * 0.49, f);
        const double w = 2 * pi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 - al, -2 * c, 1 + al, 1 + al, -2 * c, 1 - al);
    }
    void peak (double fs, double f, double q, double gainDb) noexcept
    {
        f = juce::jlimit (5.0, fs * 0.49, f);
        const double A = std::pow (10.0, gainDb / 40), w = 2 * pi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowShelf (double fs, double f, double q, double gainDb) noexcept
    {
        f = juce::jlimit (5.0, fs * 0.49, f);
        const double A = std::pow (10.0, gainDb / 40), w = 2 * pi * f / fs, c = std::cos (w), s = std::sin (w);
        const double al = s / (2 * q), sq = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) - (A - 1) * c + sq), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sq),
             (A + 1) + (A - 1) * c + sq, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sq);
    }
    void highShelf (double fs, double f, double q, double gainDb) noexcept
    {
        f = juce::jlimit (5.0, fs * 0.49, f);
        const double A = std::pow (10.0, gainDb / 40), w = 2 * pi * f / fs, c = std::cos (w), s = std::sin (w);
        const double al = s / (2 * q), sq = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) + (A - 1) * c + sq), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sq),
             (A + 1) - (A - 1) * c + sq, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sq);
    }
};

/** Filtro de un polo (pasa-bajos) con salida pasa-altos complementaria. */
struct OnePole
{
    float a = 0, z = 0;
    void setCutoff (double fs, double f) noexcept { a = (float) std::exp (-2.0 * pi * juce::jlimit (1.0, fs * 0.49, f) / fs); }
    inline float lp (float x) noexcept { z = x + a * (z - x); return z; }
    inline float hp (float x) noexcept { return x - lp (x); }
    void reset() noexcept { z = 0; }
};

//==============================================================================
/** Linea de retardo circular con lectura entera, lineal y cubica (Hermite). */
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        size = juce::nextPowerOfTwo (juce::jmax (4, maxDelaySamples + 4));
        mask = size - 1;
        buf.assign ((size_t) size, 0.0f);
        w = 0;
    }
    void reset() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); }
    int capacity() const noexcept { return size - 4; }

    inline void push (float x) noexcept { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // d = 0 devuelve la ultima muestra escrita
    inline float read (int d) const noexcept { return buf[(size_t) ((w - 1 - d) & mask)]; }
    inline float readLinear (float d) const noexcept
    {
        const int i = (int) d; const float f = d - (float) i;
        return read (i) + f * (read (i + 1) - read (i));
    }
    inline float readHermite (float d) const noexcept
    {
        d = juce::jmax (1.0f, d);
        const int i = (int) d; const float f = d - (float) i;
        const float xm1 = read (i - 1), x0 = read (i), x1 = read (i + 1), x2 = read (i + 2);
        const float c = (x1 - xm1) * 0.5f, v = x0 - x1, w2 = c + v, a = w2 + v + (x2 - x0) * 0.5f, b = w2 + a;
        return ((a * f - b) * f + c) * f + x0;
    }
    // retardo puro de 'delay' muestras
    inline float process (float x, int delay) noexcept { push (x); return read (delay); }

private:
    std::vector<float> buf;
    int size = 0, mask = 0, w = 0;
};

//==============================================================================
/** Medidor de nivel: pico (max entre lecturas) y media cuadratica suavizada. Escribe el audio, lee la UI. */
struct LevelMeter
{
    std::atomic<float> peak[2] { 0.0f, 0.0f };
    std::atomic<float> ms[2] { 0.0f, 0.0f };
    float msState[2] { 0, 0 };
    float coef = 0.999f;

    void prepare (double fs) noexcept { coef = coefForMs (50.0, fs); reset(); }
    void reset() noexcept { for (int c = 0; c < 2; ++c) { peak[c] = 0; ms[c] = 0; msState[c] = 0; } }

    void process (const float* const* ch, int numCh, int n) noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            const float* x = ch[juce::jmin (c, numCh - 1)];
            float p = 0, s = msState[c];
            for (int i = 0; i < n; ++i)
            {
                const float v = x[i];
                p = juce::jmax (p, std::abs (v));
                s = v * v + coef * (s - v * v);
            }
            msState[c] = sanitize (s);
            ms[c].store (msState[c], std::memory_order_relaxed);
            if (p > peak[c].load (std::memory_order_relaxed)) peak[c].store (p, std::memory_order_relaxed);
        }
    }
    void process (const juce::AudioBuffer<float>& b, int n) noexcept { process (b.getArrayOfReadPointers(), b.getNumChannels(), n); }

    // muestra a muestra (cuando la senal medida no existe como buffer)
    float blockPeak[2] { 0, 0 };
    inline void add (int c, float v) noexcept { const float a = std::abs (v); if (a > blockPeak[c]) blockPeak[c] = a; msState[c] = v * v + coef * (msState[c] - v * v); }
    void commit() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            msState[c] = sanitize (msState[c]);
            ms[c].store (msState[c], std::memory_order_relaxed);
            if (blockPeak[c] > peak[c].load (std::memory_order_relaxed)) peak[c].store (blockPeak[c], std::memory_order_relaxed);
            blockPeak[c] = 0;
        }
    }

    // UI: lee y reinicia el pico
    float takePeakDb (int c) noexcept  { return (float) gainToDbF (peak[c].exchange (0.0f)); }
    float rmsDb (int c) const noexcept  { return (float) gainToDbF (std::sqrt (ms[c].load())); }
    static double gainToDbF (double g) noexcept { return g > 1.0e-6 ? 20.0 * std::log10 (g) : -120.0; }
};

/** Maximo atomico de reduccion de ganancia entre lecturas. */
struct GrMeter
{
    std::atomic<float> gr { 0.0f };
    void push (float grDb) noexcept { if (grDb > gr.load (std::memory_order_relaxed)) gr.store (grDb, std::memory_order_relaxed); }
    float take() noexcept { return gr.exchange (0.0f); }
};

//==============================================================================
/** Estimador de true peak: sobremuestreo x4 con FIR polifasico (48 taps, sinc con ventana de Kaiser), BS.1770-4 anexo 2. */
class TruePeak
{
public:
    static constexpr int phases = 4, tapsPerPhase = 12;
    TruePeak()
    {
        const int N = phases * tapsPerPhase;
        const double beta = 6.0;
        auto bessel = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 25; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        for (int k = 0; k < N; ++k)
        {
            const double m = k - (N - 1) * 0.5;
            const double xx = m / phases;
            const double sinc = std::abs (xx) < 1e-9 ? 1.0 : std::sin (pi * xx) / (pi * xx);
            const double r = 2.0 * k / (N - 1) - 1.0;
            const double win = bessel (beta * std::sqrt (juce::jmax (0.0, 1 - r * r))) / bessel (beta);
            h[k % phases][k / phases] = (float) (sinc * win);
        }
    }
    void reset() noexcept { std::fill (std::begin (hist), std::end (hist), 0.0f); pos = 0; }
    /** Devuelve el pico absoluto (lineal) entre las 4 sub-muestras de esta muestra. */
    inline float process (float x) noexcept
    {
        hist[pos] = x; hist[pos + tapsPerPhase] = x;
        pos = (pos + 1) % tapsPerPhase;
        float m = 0;
        for (int p = 0; p < phases; ++p)
        {
            float acc = 0;
            for (int t = 0; t < tapsPerPhase; ++t) acc += h[p][t] * hist[pos + tapsPerPhase - 1 - t];
            m = juce::jmax (m, std::abs (acc));
        }
        return m;
    }
    static constexpr int latency() noexcept { return tapsPerPhase / 2; }

private:
    float h[phases][tapsPerPhase] {};
    float hist[2 * tapsPerPhase] {};
    int pos = 0;
};

//==============================================================================
/** Suavizador simple por bloques (rampa lineal en N muestras). */
struct Ramp
{
    float cur = 0, target = 0, step = 0; int left = 0, len = 1;
    void prepare (double fs, double ms) noexcept { len = juce::jmax (1, (int) (fs * ms * 0.001)); }
    void reset (float v) noexcept { cur = target = v; left = 0; step = 0; }
    void set (float v) noexcept
    {
        if (v == target) return;
        target = v; left = len; step = (target - cur) / (float) len;
    }
    inline float next() noexcept
    {
        if (left > 0) { cur += step; if (--left == 0) cur = target; }
        return cur;
    }
    // avanza n muestras y devuelve el valor final
    inline float skip (int n) noexcept
    {
        if (left > 0) { const int k = juce::jmin (n, left); cur += step * (float) k; left -= k; if (left == 0) cur = target; }
        return cur;
    }
    bool smoothing() const noexcept { return left > 0; }
};

/** Suavizado exponencial (para frecuencias de filtro: 50 ms). */
struct Smooth
{
    float cur = 0, coef = 0;
    void prepare (double fs, double ms, int blockStep) noexcept { coef = (float) std::exp (-(double) blockStep / (0.001 * ms * fs)); }
    void reset (float v) noexcept { cur = v; }
    inline float tick (float target) noexcept { cur = target + coef * (cur - target); return cur; }
};

inline float softClip (float x) noexcept { return std::tanh (x); }

/** Pan/balance de potencia constante normalizado a 0 dB en el centro (p en -1..+1). */
inline void balanceGains (float p, float& gl, float& gr) noexcept
{
    const float th = (juce::jlimit (-1.0f, 1.0f, p) + 1.0f) * 0.25f * (float) pi;
    gl = juce::jmin (1.0f, std::sqrt (2.0f) * std::cos (th));
    gr = juce::jmin (1.0f, std::sqrt (2.0f) * std::sin (th));
}
} // namespace rs::dsp
