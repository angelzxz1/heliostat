#pragma once
// Analizador de espectro para las pantallas tactiles.
// Hilo de audio: push() copia muestras a un anillo (sin locks ni reservas).
// Hilo de mensajes: compute() toma las ultimas 4096 muestras, FFT con ventana de Hann y
// reduce a 96 bandas logaritmicas (20 Hz - 20 kHz) en dBFS, con caida suave como un analizador de equipo.
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>

namespace rs::dsp
{
class SpectrumAnalyzer
{
public:
    static constexpr int fftOrder = 12, fftSize = 1 << fftOrder, ringSize = 8192, numBins = 96;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        ring.assign ((size_t) ringSize, 0.0f);
        writePos.store (0);
        smooth.fill (-120.0f);
        // bordes de las bandas en Hz
        for (int i = 0; i <= numBins; ++i)
            edges[(size_t) i] = (float) (20.0 * std::pow (1000.0, (double) i / numBins));
        double wsum = 0;
        juce::HeapBlock<float> w (fftSize);
        juce::FloatVectorOperations::fill (w.get(), 1.0f, fftSize);
        window.multiplyWithWindowingTable (w.get(), (size_t) fftSize);
        for (int i = 0; i < fftSize; ++i) wsum += w[i];
        norm = (float) (2.0 / wsum);
    }

    /** Hilo de audio: mezcla a mono y guarda. */
    void push (const float* l, const float* r, int n) noexcept
    {
        if (ring.empty()) return;
        int w = writePos.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
            ring[(size_t) ((w + i) & (ringSize - 1))] = 0.5f * (l[i] + r[i]);
        writePos.store ((w + n) & (ringSize - 1), std::memory_order_release);
    }

    /** Hilo de mensajes. */
    void compute (std::array<float, numBins>& out)
    {
        if (ring.empty()) { out.fill (-120.0f); return; }
        const int w = writePos.load (std::memory_order_acquire);
        work.assign ((size_t) fftSize * 2, 0.0f);
        for (int i = 0; i < fftSize; ++i)
            work[(size_t) i] = ring[(size_t) ((w - fftSize + i + ringSize) & (ringSize - 1))];
        window.multiplyWithWindowingTable (work.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (work.data(), true);

        const double binHz = fs / fftSize;
        for (int b = 0; b < numBins; ++b)
        {
            const double f0 = edges[(size_t) b], f1 = edges[(size_t) b + 1];
            const int k0 = juce::jlimit (1, fftSize / 2 - 1, (int) std::floor (f0 / binHz));
            const int k1 = juce::jlimit (k0, fftSize / 2 - 1, (int) std::ceil (f1 / binHz));
            float m = 0;
            if (k1 - k0 <= 1)
            {   // banda mas estrecha que un bin: interpolar en el centro
                const double c = std::sqrt (f0 * f1) / binHz;
                const int k = juce::jlimit (1, fftSize / 2 - 2, (int) c);
                const float t = (float) (c - k);
                m = work[(size_t) k] * (1.0f - t) + work[(size_t) k + 1] * t;
            }
            else
                for (int k = k0; k < k1; ++k) m = juce::jmax (m, work[(size_t) k]);
            const float db = m * norm > 1.0e-7f ? 20.0f * std::log10 (m * norm) : -140.0f;
            float& s = smooth[(size_t) b];
            s = db > s ? db : s + 0.35f * (db - s);     // ataque inmediato, caida ~ 1/3 por cuadro
            out[(size_t) b] = juce::jlimit (-140.0f, 12.0f, s);
        }
    }

private:
    double fs = 48000.0;
    std::vector<float> ring, work;
    std::atomic<int> writePos { 0 };
    std::array<float, numBins + 1> edges {};
    std::array<float, numBins> smooth {};
    float norm = 1.0f;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false };
};
} // namespace rs::dsp
