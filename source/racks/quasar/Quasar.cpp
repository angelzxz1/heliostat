#include "Quasar.h"

namespace rs
{
namespace
{
double syncBeats (float pos) noexcept   // mismas divisiones que Orbit
{
    static const double beats[] = { 8.0, 4.0, 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 0.125 };
    return beats[juce::jlimit (0, 7, (int) (pos * 8.0f))];
}
}

void QuasarProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    mixR.prepare (fs, 20.0); mixR.reset ((float) params.value (mix) * 0.01f);
    outR.prepare (fs, 20.0); outR.reset (dbToGain (params.value (output)));
    inMeter.prepare (fs); outMeter.prepare (fs);
    phase = 0;
    reset();
}

void QuasarProcessor::reset()
{
    for (auto& s : svf) s.reset();
    envF[0] = envF[1] = 0;
    fInit = false;
    ctl = 0;
}

void QuasarProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext& ctx)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    const int md = juce::jlimit (0, 2, params.index (mode));
    const double base = params.value (freq), oct = params.value (range);
    const double q = 0.7 * std::pow (2.0, params.value (reso) * 0.01 * 4.5);
    const bool lowPass = params.on (lp), st = params.on (stereo);
    const float makeup = lowPass ? 1.0f : (float) std::sqrt (q);   // el pasabanda tiene ganancia 1 en el pico
    const double sensDb = params.value (sens);
    const double sp = params.value (speed) * 0.01;
    const float att = dsp::coefForMs (40.0 * std::pow (0.05, sp), fs), rel = dsp::coefForMs (400.0 * std::pow (0.1, sp), fs);
    // el pedal y los cambios de FREQ se suavizan (20 ms) para que no "crujan"
    const float fCoef = (float) std::exp (-(double) ctlStep / (0.020 * fs));

    double hz = params.value (rate);
    if (params.on (sync))
    {
        const double beats = syncBeats (params.pos (rate));
        hz = juce::jlimit (20.0, 400.0, ctx.bpm) / 60.0 / beats;
        if (ctx.isPlaying) { const double p = ctx.ppqPosition / beats; phase = p - std::floor (p); }
    }
    const double inc = hz / fs;
    mixR.set ((float) params.value (mix) * 0.01f);
    outR.set (dbToGain (params.value (output)));
    const float fMax = (float) std::log2 (juce::jmin (fs * 0.45, 12000.0)), fMin = (float) std::log2 (40.0);

    for (int i = 0; i < n; ++i)
    {
        const float m = mixR.next(), g = outR.next();
        const float xs[2] = { dsp::sanitize (ch[0][i]), dsp::sanitize (ch[1][i]) };
        // detector de envolvente (pico con ataque / suelta)
        for (int c = 0; c < 2; ++c)
        {
            const float a = std::abs (st ? xs[c] : 0.5f * (xs[0] + xs[1]));
            float& e = envF[c];
            e = a > e ? att * e + (1 - att) * a : rel * e + (1 - rel) * a;
        }
        phase += inc; if (phase >= 1.0) phase -= 1.0;

        if (ctl == 0)
        {
            for (int c = 0; c < 2; ++c)
            {
                double target;   // log2 de la frecuencia
                if (md == pedal) target = std::log2 (base);
                else if (md == autoWah)
                {
                    double ph = phase + (st && c == 1 ? 0.25 : 0.0); if (ph >= 1.0) ph -= 1.0;
                    const double lfo = 0.5 - 0.5 * std::cos (2.0 * dsp::pi * ph);   // 0 … 1, arranca abajo
                    target = std::log2 (base) + oct * lfo;
                }
                else
                {
                    const double eDb = 20.0 * std::log10 (juce::jmax (1.0e-6f, envF[c]));
                    const double e01 = juce::jlimit (0.0, 1.0, (eDb + sensDb) / 24.0 + 1.0);   // 24 dB de recorrido
                    target = std::log2 (base) + oct * e01;
                }
                const float t = juce::jlimit (fMin, fMax, (float) target);
                logF[c] = fInit ? t + fCoef * (logF[c] - t) : t;
                co[c].set (lowPass ? dsp::SvfShape::lowpass : dsp::SvfShape::bandpass, fs, std::exp2 ((double) logF[c]), q, 0.0);
            }
            fInit = true;
        }
        if (++ctl == ctlStep) ctl = 0;

        for (int c = 0; c < 2; ++c)
        {
            const float x = xs[c];
            const float y = svf[c].process (co[c], x) * makeup;
            ch[c][i] = dsp::sanitize ((x + m * (y - x)) * g);
        }
    }
    for (auto& s : svf) s.sanitize();
    lastHz.store (std::exp2 (logF[0]), std::memory_order_relaxed);
    outMeter.process (io, n);
}

void QuasarProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
    f.extra[0] = lastHz.load (std::memory_order_relaxed);
}
} // namespace rs
