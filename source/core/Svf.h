#pragma once
// Filtro de estado variable con integracion trapezoidal (topologia de A. Simper / Cytomic).
// Permite cambiar los coeficientes en cada muestra sin artefactos: lo usan las bandas dinamicas
// de Nebula y Pulsar. La misma matematica se evalua en ui/src/screens/eqmath.ts para dibujar las curvas.
#include <cmath>
#include <juce_core/juce_core.h>

namespace rs::dsp
{
enum class SvfShape { bell, lowShelf, highShelf, lowpass, highpass, notch, bandpass, tilt, allpass };

struct SvfCoefs
{
    float a1 = 1, a2 = 0, a3 = 0;    // integradores
    float m0 = 1, m1 = 0, m2 = 0;    // mezcla de salidas (entrada, pasabanda, pasabajos)
    float outGain = 1;               // TILT: -g/2 en graves, +g/2 en agudos

    /** f en Hz, q > 0, gainDb solo para bell / shelves / tilt. */
    void set (SvfShape shape, double fs, double f, double q, double gainDb) noexcept
    {
        f = juce::jlimit (5.0, fs * 0.49, f);
        q = juce::jmax (0.025, q);
        const double A = std::pow (10.0, gainDb / 40.0);
        double g = std::tan (juce::MathConstants<double>::pi * f / fs);
        double k = 1.0 / q;
        outGain = 1.0f;
        switch (shape)
        {
            case SvfShape::bell:      k = 1.0 / (q * A); m0 = 1; m1 = (float) (k * (A * A - 1.0)); m2 = 0; break;
            case SvfShape::lowShelf:  g /= std::sqrt (A); m0 = 1; m1 = (float) (k * (A - 1.0)); m2 = (float) (A * A - 1.0); break;
            case SvfShape::highShelf: g *= std::sqrt (A); m0 = (float) (A * A); m1 = (float) (k * (1.0 - A) * A); m2 = (float) (1.0 - A * A); break;
            case SvfShape::tilt:      g *= std::sqrt (A); m0 = (float) (A * A); m1 = (float) (k * (1.0 - A) * A); m2 = (float) (1.0 - A * A); outGain = (float) (1.0 / A); break;
            case SvfShape::lowpass:   m0 = 0; m1 = 0; m2 = 1; break;
            case SvfShape::highpass:  m0 = 1; m1 = (float) -k; m2 = -1; break;
            case SvfShape::notch:     m0 = 1; m1 = (float) -k; m2 = 0; break;
            case SvfShape::bandpass:  m0 = 0; m1 = (float) k; m2 = 0; break;        // ganancia 1 en el pico
            case SvfShape::allpass:   m0 = 1; m1 = (float) (-2.0 * k); m2 = 0; break;
        }
        a1 = (float) (1.0 / (1.0 + g * (g + k)));
        a2 = (float) (g * a1);
        a3 = (float) (g * a2);
    }
};

struct SvfState
{
    float ic1 = 0, ic2 = 0;
    void reset() noexcept { ic1 = ic2 = 0; }
    void sanitize() noexcept
    {
        if (! std::isfinite (ic1) || std::abs (ic1) > 1.0e6f) ic1 = 0;
        if (! std::isfinite (ic2) || std::abs (ic2) > 1.0e6f) ic2 = 0;
        if (std::abs (ic1) < 1.0e-20f) ic1 = 0;
        if (std::abs (ic2) < 1.0e-20f) ic2 = 0;
    }

    inline float process (const SvfCoefs& c, float v0) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = c.a1 * ic1 + c.a2 * v3;
        const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return (c.m0 * v0 + c.m1 * v1 + c.m2 * v2) * c.outGain;
    }
};

/** Polo simple TPT (cortes de 6 dB/oct). */
struct OnePoleTpt
{
    float G = 0, s = 0;
    void set (double fs, double f) noexcept
    {
        const double g = std::tan (juce::MathConstants<double>::pi * juce::jlimit (5.0, fs * 0.49, f) / fs);
        G = (float) (g / (1.0 + g));
    }
    void reset() noexcept { s = 0; }
    inline float lowpass (float x) noexcept { const float v = (x - s) * G; const float lp = v + s; s = lp + v; return lp; }
    inline float highpass (float x) noexcept { return x - lowpass (x); }
};

/** Q de cada seccion de segundo orden de un Butterworth de orden n (par). */
inline double butterworthQ (int order, int section) noexcept
{
    return 1.0 / (2.0 * std::cos ((2.0 * section + 1.0) * juce::MathConstants<double>::pi / (2.0 * order)));
}
} // namespace rs::dsp
