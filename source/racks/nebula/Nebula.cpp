#include "Nebula.h"

namespace rs
{
namespace
{
constexpr int sub = 32;   // sub-bloque de control (parametros y cruces)

inline float fastDbToGain (float db) noexcept { return std::exp (db * 0.11512925f); }
inline float fastGainToDb (float g) noexcept { return g > 1.0e-6f ? 8.6858896f * std::log (g) : -120.0f; }
} // namespace

float NebulaProcessor::Dynamics::process (float level, float thr, float range, float kneeDb, float slope,
                                          float att, float rel, float detRel, float sustainCoef, bool) noexcept
{
    env = level > env ? level : level + detRel * (env - level);
    const float over = fastGainToDb (env) - thr;
    float y;
    if (kneeDb > 0.01f)
        y = over <= -0.5f * kneeDb ? 0.0f : over >= 0.5f * kneeDb ? over : (over + 0.5f * kneeDb) * (over + 0.5f * kneeDb) / (2.0f * kneeDb);
    else
        y = juce::jmax (0.0f, over);
    const float amount = y * slope;
    const float target = range < 0.0f ? -juce::jmin (-range, amount) : juce::jmin (range, amount);
    const float c = std::abs (target) > std::abs (cur) ? att : rel;
    cur = target + c * (cur - target);
    sustain = std::abs (cur) + sustainCoef * (sustain - std::abs (cur));
    return cur;
}

void NebulaProcessor::prepare (double sampleRate, int maxBlock, int)
{
    fs = sampleRate;
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (1, maxBlock), 2 };
    using LR = juce::dsp::LinkwitzRileyFilterType;
    for (auto* f : { &split[0], &split[1], &split[2] }) { f->prepare (spec); f->setType (LR::lowpass); }
    for (auto* f : { &apLow2, &apLow3, &apMid3, &dryAp[0], &dryAp[1], &dryAp[2] }) { f->prepare (spec); f->setType (LR::allpass); }
    for (int i = 0; i < 3; ++i) { xoSm[i].prepare (fs, 60.0, sub); xoSm[i].reset ((float) params.value (xover1 + i)); }
    float f[3] = { xoSm[0].cur, xoSm[1].cur, xoSm[2].cur };
    updateCrossovers (f);
    for (int d = 0; d < numDyn; ++d)
    {
        dynFreqSm[d].prepare (fs, 50.0, 8); dynFreqSm[d].reset ((float) params.value (dynParam (d, dFreq)));
        dynQSm[d].prepare (fs, 50.0, 8);    dynQSm[d].reset ((float) params.value (dynParam (d, dQ)));
    }
    outRamp.prepare (fs, 20.0); outRamp.reset (dbToGain (params.value (output)));
    mixRamp.prepare (fs, 20.0); mixRamp.reset ((float) params.value (mix) * 0.01f);
    inMeter.prepare (fs); outMeter.prepare (fs);
    preSpec.prepare (fs); postSpec.prepare (fs);
    reset();
}

void NebulaProcessor::reset()
{
    for (auto* f : { &split[0], &split[1], &split[2], &apLow2, &apLow3, &apMid3, &dryAp[0], &dryAp[1], &dryAp[2] }) f->reset();
    for (auto& d : bandDyn) d.reset();
    for (auto& d : dynDyn) d.reset();
    for (int d = 0; d < numDyn; ++d) for (int c = 0; c < 2; ++c) { dynFilter[d][c].reset(); dynDetect[d][c].reset(); }
    for (auto& v : bandDelta) v.store (0.0f);
}

void NebulaProcessor::updateCrossovers (const float f[3])
{
    // los cruces se mantienen ordenados con al menos media octava entre ellos
    const float f1 = juce::jlimit (20.0f, 2000.0f, f[0]);
    const float f2 = juce::jlimit (f1 * 1.414f, 16000.0f, f[1]);
    const float f3 = juce::jlimit (f2 * 1.414f, (float) (fs * 0.45), f[2]);
    split[0].setCutoffFrequency (f1); split[1].setCutoffFrequency (f2); split[2].setCutoffFrequency (f3);
    apLow2.setCutoffFrequency (f2); apLow3.setCutoffFrequency (f3); apMid3.setCutoffFrequency (f3);
    dryAp[0].setCutoffFrequency (f1); dryAp[1].setCutoffFrequency (f2); dryAp[2].setCutoffFrequency (f3);
}

void NebulaProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    preSpec.push (ch[0], ch[1], n);

    const float slope = 1.0f - 1.0f / (float) juce::jmax (1.0, params.value (ratio));
    const float kneeDb = (float) params.value (knee);
    const bool autoR = params.on (autoRel);
    const float detRel = dsp::coefForMs (20.0, fs), sustainCoef = dsp::coefForMs (300.0, fs);
    outRamp.set (dbToGain (params.value (output)));
    mixRamp.set ((float) params.value (mix) * 0.01f);

    struct BandCfg { float thr, range, att, relFast, relSlow, gain; bool on, solo; };
    BandCfg bc[numBands], dc[numDyn];
    bool dynOn[numDyn];
    bool anySolo = false;
    for (int b = 0; b < numBands; ++b)
    {
        auto& c = bc[b];
        c.thr = (float) params.value (bandParam (b, bThresh)); c.range = (float) params.value (bandParam (b, bRange));
        const double rel = params.value (bandParam (b, bRelease));
        c.att = dsp::coefForMs (params.value (bandParam (b, bAttack)), fs);
        c.relFast = dsp::coefForMs (rel, fs); c.relSlow = dsp::coefForMs (rel * 3.0, fs);
        c.gain = (float) params.value (bandParam (b, bGain));
        c.on = params.on (bandParam (b, bOn)); c.solo = params.on (bandParam (b, bSolo));
        anySolo = anySolo || c.solo;
    }
    for (int d = 0; d < numDyn; ++d)
    {
        auto& c = dc[d];
        dynOn[d] = params.on (dynParam (d, dOn));
        c.thr = (float) params.value (dynParam (d, dThresh)); c.range = (float) params.value (dynParam (d, dRange));
        const double rel = params.value (dynParam (d, dRelease));
        c.att = dsp::coefForMs (params.value (dynParam (d, dAttack)), fs);
        c.relFast = dsp::coefForMs (rel, fs); c.relSlow = dsp::coefForMs (rel * 3.0, fs);
        c.gain = (float) params.value (dynParam (d, dGain));
        c.on = dynOn[d]; c.solo = dynOn[d] && params.on (dynParam (d, dSolo));
        anySolo = anySolo || c.solo;
    }
    auto relFor = [autoR] (const BandCfg& c, const Dynamics& d)
    {   // AUTO REL: se alarga hasta x3 cuanto mas sostenida es la reduccion
        return autoR ? c.relFast + (c.relSlow - c.relFast) * juce::jmin (1.0f, d.sustain / 6.0f) : c.relFast;
    };

    float blockGr = 0;
    for (int start = 0; start < n; start += sub)
    {
        const int len = juce::jmin (sub, n - start);
        float xf[3];
        for (int k = 0; k < 3; ++k) xf[k] = xoSm[k].tick ((float) params.value (xover1 + k));
        updateCrossovers (xf);
        float relB[numBands], relD[numDyn];
        for (int b = 0; b < numBands; ++b) relB[b] = relFor (bc[b], bandDyn[b]);
        for (int d = 0; d < numDyn; ++d) relD[d] = relFor (dc[d], dynDyn[d]);

        for (int i = start; i < start + len; ++i)
        {
            float band[numBands][2], dry[2], x[2];
            for (int c = 0; c < 2; ++c)
            {
                x[c] = ch[c][i];
                float lo, hi1, m1, hi2, m2, hi3;
                split[0].processSample (c, x[c], lo, hi1);
                lo = apLow3.processSample (c, apLow2.processSample (c, lo));
                split[1].processSample (c, hi1, m1, hi2);
                m1 = apMid3.processSample (c, m1);
                split[2].processSample (c, hi2, m2, hi3);
                band[0][c] = lo; band[1][c] = m1; band[2][c] = m2; band[3][c] = hi3;
                dry[c] = dryAp[2].processSample (c, dryAp[1].processSample (c, dryAp[0].processSample (c, x[c])));
            }

            float y[2] = { 0, 0 }, solo[2] = { 0, 0 };
            for (int b = 0; b < numBands; ++b)
            {
                const auto& c = bc[b];
                float g = 1.0f;
                if (c.on)
                {
                    const float lvl = juce::jmax (std::abs (band[b][0]), std::abs (band[b][1]));
                    const float delta = bandDyn[b].process (lvl, c.thr, c.range, kneeDb, slope, c.att, relB[b], detRel, sustainCoef, autoR);
                    g = fastDbToGain (delta + c.gain);
                    blockGr = juce::jmax (blockGr, -delta);
                }
                for (int k = 0; k < 2; ++k)
                {
                    y[k] += band[b][k] * g;
                    if (c.solo) solo[k] += band[b][k] * g;
                }
            }

            // bandas dinamicas flotantes, en serie sobre la suma
            for (int d = 0; d < numDyn; ++d)
            {
                if (! dynOn[d]) continue;
                const auto& c = dc[d];
                if (((i - start) & 7) == 0)
                {
                    const float f = dynFreqSm[d].tick ((float) params.value (dynParam (d, dFreq)));
                    const float q = dynQSm[d].tick ((float) params.value (dynParam (d, dQ)));
                    dynDetectC[d].set (dsp::SvfShape::bandpass, fs, f, q, 0.0);
                    dynFilterC[d].set (dsp::SvfShape::bell, fs, f, q, c.gain + dynDyn[d].cur);
                }
                float sc[2];
                for (int k = 0; k < 2; ++k) sc[k] = dynDetect[d][k].process (dynDetectC[d], x[k]);
                const float lvl = juce::jmax (std::abs (sc[0]), std::abs (sc[1]));
                const float delta = dynDyn[d].process (lvl, c.thr, c.range, kneeDb, slope, c.att, relD[d], detRel, sustainCoef, autoR);
                blockGr = juce::jmax (blockGr, -delta);
                for (int k = 0; k < 2; ++k)
                {
                    y[k] = dynFilter[d][k].process (dynFilterC[d], y[k]);
                    if (c.solo) solo[k] += sc[k] * fastDbToGain (c.gain + delta);
                }
            }

            const float mx = mixRamp.next(), og = outRamp.next();
            for (int k = 0; k < 2; ++k)
            {
                const float wet = anySolo ? solo[k] : y[k];
                ch[k][i] = dsp::sanitize ((anySolo ? wet : dry[k] + mx * (wet - dry[k])) * og);
            }
        }
    }

    for (int d = 0; d < numDyn; ++d) for (int c = 0; c < 2; ++c) { dynFilter[d][c].sanitize(); dynDetect[d][c].sanitize(); }
    for (auto* f : { &split[0], &split[1], &split[2], &apLow2, &apLow3, &apMid3, &dryAp[0], &dryAp[1], &dryAp[2] }) f->snapToZero();
    for (int b = 0; b < numBands; ++b) bandDelta[b].store (bc[b].on ? bandDyn[b].cur : 0.0f, std::memory_order_relaxed);
    for (int d = 0; d < numDyn; ++d) bandDelta[numBands + d].store (dynOn[d] ? dynDyn[d].cur : 0.0f, std::memory_order_relaxed);
    grMeter.push (blockGr);
    outMeter.process (io, n);
    postSpec.push (ch[0], ch[1], n);
}

void NebulaProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
    f.gr = grMeter.take();
    for (int b = 0; b < numBands + numDyn; ++b) f.extra[(size_t) b] = bandDelta[b].load (std::memory_order_relaxed);
    postSpec.compute (f.specPost);
    preSpec.compute (f.specPre);
    f.specMask = 3;
}
} // namespace rs
