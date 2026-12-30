#include "Pulsar.h"

namespace rs
{
namespace
{
constexpr int sub = 16;   // coeficientes cada 16 muestras
inline float fastGainToDb (float g) noexcept { return g > 1.0e-6f ? 8.6858896f * std::log (g) : -120.0f; }
inline bool hasGain (int type) noexcept
{
    return type == PulsarProcessor::bell || type == PulsarProcessor::lowShelf || type == PulsarProcessor::highShelf || type == PulsarProcessor::tilt;
}
} // namespace

void PulsarProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    for (int b = 0; b < numBands; ++b)
    {
        auto& bd = bands[b];
        bd.freqSm.prepare (fs, 30.0, sub); bd.freqSm.reset ((float) params.value (bandParam (b, fFreq)));
        bd.gainSm.prepare (fs, 30.0, sub); bd.gainSm.reset ((float) params.value (bandParam (b, fGain)));
        bd.qSm.prepare (fs, 30.0, sub);    bd.qSm.reset ((float) params.value (bandParam (b, fQ)));
        bd.wasOn = params.on (bandParam (b, fOn));
        updateBand (b, params.index (bandParam (b, fType)), params.index (bandParam (b, fSlope)));
    }
    outRamp.prepare (fs, 20.0); outRamp.reset (dbToGain (params.value (output)));
    inMeter.prepare (fs); outMeter.prepare (fs);
    preSpec.prepare (fs); postSpec.prepare (fs);
    reset();
}

void PulsarProcessor::reset()
{
    for (auto& b : bands) b.reset();
    for (auto& d : bandDelta) d.store (0.0f);
}

void PulsarProcessor::updateBand (int b, int type, int slope)
{
    auto& bd = bands[b];
    const double f = bd.freqSm.cur, q = bd.qSm.cur;
    const double g = bd.gainSm.cur + (hasGain (type) ? bd.delta : 0.0f);
    const int prevStages = bd.useOnePole ? 0 : bd.stages;
    bd.useOnePole = false;
    bd.stages = 1;
    using S = dsp::SvfShape;
    switch (type)
    {
        case bell:      bd.coefs[0].set (S::bell, fs, f, q, g); break;
        case lowShelf:  bd.coefs[0].set (S::lowShelf, fs, f, q * 0.7071, g); break;
        case highShelf: bd.coefs[0].set (S::highShelf, fs, f, q * 0.7071, g); break;
        case tilt:      bd.coefs[0].set (S::tilt, fs, f, q * 0.5, g); break;
        case notch:     bd.coefs[0].set (S::notch, fs, f, q, 0.0); break;
        case bandPass:  bd.coefs[0].set (S::bandpass, fs, f, q, 0.0); break;
        case lowCut:
        case highCut:
        default:
        {
            const auto shape = type == lowCut ? S::highpass : S::lowpass;
            if (slope <= 0)
            {
                bd.useOnePole = true;
                for (auto& o : bd.onePole) o.set (fs, f);
                break;
            }
            const int order = 2 << (slope - 1);            // 12, 24, 48, 96 dB/oct -> orden 2, 4, 8, 16
            bd.stages = juce::jmin (maxStages, order / 2);
            for (int s = 0; s < bd.stages; ++s)
            {
                double qs = dsp::butterworthQ (order, s);
                if (s == bd.stages - 1) qs *= q;                // Q = resonancia de la ultima seccion (1 = Butterworth)
                bd.coefs[s].set (shape, fs, f, qs, 0.0);
            }
            break;
        }
    }
    // secciones que se empiezan a usar: estado limpio
    for (int s = prevStages; s < bd.stages; ++s) for (auto& c : bd.state) c[s].reset();

    // detector de la dinamica: en la zona de accion del filtro
    switch (type)
    {
        case lowShelf:  bd.detC.set (S::lowpass, fs, f, 0.7071, 0.0); break;
        case highShelf:
        case tilt:      bd.detC.set (S::highpass, fs, f, 0.7071, 0.0); break;
        default:        bd.detC.set (S::bandpass, fs, f, q, 0.0); break;
    }
}

float PulsarProcessor::processBand (Band& bd, int type, float x, int c) noexcept
{
    if (bd.useOnePole) return type == lowCut ? bd.onePole[c].highpass (x) : bd.onePole[c].lowpass (x);
    for (int s = 0; s < bd.stages; ++s) x = bd.state[c][s].process (bd.coefs[s], x);
    return x;
}

void PulsarProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    const int an = params.index (analyzer);
    analyzerMode.store (an, std::memory_order_relaxed);
    if (an == 1 || an == 3) preSpec.push (ch[0], ch[1], n);
    outRamp.set (dbToGain (params.value (output)));

    struct Cfg { int band, type, slope, place; bool dyn; float thr, range; };
    Cfg act[numBands];
    int numAct = 0;
    for (int b = 0; b < numBands; ++b)
    {
        auto& bd = bands[b];
        const bool on = params.on (bandParam (b, fOn));
        if (on && ! bd.wasOn) bd.reset();
        bd.wasOn = on;
        if (! on) { bd.delta = 0; continue; }
        Cfg c;
        c.band = b;
        c.type = params.index (bandParam (b, fType));
        c.slope = params.index (bandParam (b, fSlope));
        c.place = params.index (bandParam (b, fPlace));
        c.range = (float) params.value (bandParam (b, fRange));
        c.thr = (float) params.value (bandParam (b, fThresh));
        c.dyn = hasGain (c.type) && std::abs (c.range) > 0.05f;
        if (! c.dyn) bd.delta = 0;
        act[numAct++] = c;
    }

    const float att = dsp::coefForMs (3.0, fs), rel = dsp::coefForMs (80.0, fs);
    const float envRel = dsp::coefForMs (40.0, fs);
    constexpr float knee = 6.0f, ratioSlope = 0.5f;

    for (int start = 0; start < n; start += sub)
    {
        const int len = juce::jmin (sub, n - start);
        for (int k = 0; k < numAct; ++k)
        {
            const auto& c = act[k];
            auto& bd = bands[c.band];
            bd.freqSm.tick ((float) params.value (bandParam (c.band, fFreq)));
            bd.gainSm.tick ((float) params.value (bandParam (c.band, fGain)));
            bd.qSm.tick ((float) params.value (bandParam (c.band, fQ)));
            updateBand (c.band, c.type, c.slope);
        }

        for (int i = start; i < start + len; ++i)
        {
            float L = ch[0][i], R = ch[1][i];
            for (int k = 0; k < numAct; ++k)
            {
                const auto& c = act[k];
                auto& bd = bands[c.band];
                float a = L, b2 = R;       // canales del dominio de la banda
                bool two = true;
                float m = 0, s = 0;
                switch (c.place)
                {
                    case left:  two = false; a = L; break;
                    case right: two = false; a = R; break;
                    case mid:   m = 0.5f * (L + R); s = 0.5f * (L - R); two = false; a = m; break;
                    case side:  m = 0.5f * (L + R); s = 0.5f * (L - R); two = false; a = s; break;
                    default: break;
                }

                if (c.dyn)
                {
                    float lvl = std::abs (bd.det[0].process (bd.detC, a));
                    if (two) lvl = juce::jmax (lvl, std::abs (bd.det[1].process (bd.detC, b2)));
                    bd.env = lvl > bd.env ? lvl : lvl + envRel * (bd.env - lvl);
                    const float over = fastGainToDb (bd.env) - c.thr;
                    const float y = over <= -0.5f * knee ? 0.0f : over >= 0.5f * knee ? over : (over + 0.5f * knee) * (over + 0.5f * knee) / (2.0f * knee);
                    const float amount = y * ratioSlope;
                    const float target = c.range < 0 ? -juce::jmin (-c.range, amount) : juce::jmin (c.range, amount);
                    const float coef = std::abs (target) > std::abs (bd.delta) ? att : rel;
                    bd.delta = target + coef * (bd.delta - target);
                }

                a = processBand (bd, c.type, a, 0);
                if (two) b2 = processBand (bd, c.type, b2, 1);
                switch (c.place)
                {
                    case left:  L = a; break;
                    case right: R = a; break;
                    case mid:   L = a + s; R = a - s; break;
                    case side:  L = m + a; R = m - a; break;
                    default:    L = a; R = b2; break;
                }
            }
            const float og = outRamp.next();
            ch[0][i] = dsp::sanitize (L * og);
            ch[1][i] = dsp::sanitize (R * og);
        }
    }

    for (auto& bd : bands)
    {
        for (auto& st : bd.state) for (auto& x : st) x.sanitize();
        for (auto& d : bd.det) d.sanitize();
        for (auto& o : bd.onePole) if (! std::isfinite (o.s) || std::abs (o.s) > 1.0e6f) o.s = 0;
    }
    for (int b = 0; b < numBands; ++b) bandDelta[b].store (bands[b].delta, std::memory_order_relaxed);
    outMeter.process (io, n);
    if (an == 2 || an == 3) postSpec.push (ch[0], ch[1], n);
}

void PulsarProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
    f.gr = 0;
    for (int b = 0; b < numBands; ++b) f.extra[(size_t) b] = bandDelta[b].load (std::memory_order_relaxed);
    const int an = analyzerMode.load (std::memory_order_relaxed);
    f.specMask = 0;
    if (an == 2 || an == 3) { postSpec.compute (f.specPost); f.specMask |= 1; }
    if (an == 1 || an == 3) { preSpec.compute (f.specPre); f.specMask |= 2; }
}
} // namespace rs
