#include "Corona.h"

namespace rs
{
namespace
{
// tiempos base de las lineas (ms) por tipo: ROOM, PLATE, HALL
constexpr float baseMs[3][8] = {
    { 17.1f, 19.7f, 23.3f, 27.9f, 31.1f, 35.3f, 39.7f, 43.1f },
    { 29.3f, 33.7f, 37.1f, 41.9f, 47.3f, 53.1f, 59.7f, 63.9f },
    { 47.1f, 55.3f, 61.7f, 71.3f, 79.9f, 88.1f, 97.3f, 107.9f } };
constexpr float diffMs[4] = { 4.7f, 3.6f, 12.7f, 9.3f };
// reflexiones tempranas: (ms, ganancia, lado) ROOM densas, HALL espaciadas, PLATE ninguna
constexpr float erRoom[8][2] = { { 4.3f, 0.62f }, { 7.9f, -0.5f }, { 11.2f, 0.45f }, { 14.6f, -0.38f }, { 19.3f, 0.33f }, { 23.9f, -0.28f }, { 29.1f, 0.22f }, { 35.7f, -0.17f } };
constexpr float erHall[6][2] = { { 14.1f, 0.5f }, { 26.3f, -0.42f }, { 39.7f, 0.36f }, { 52.9f, -0.3f }, { 67.3f, 0.24f }, { 81.1f, -0.18f } };
}

void CoronaProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    const double msToS = fs * 0.001;
    pre.prepare ((int) (210 * msToS));
    er.prepare ((int) (90 * msToS));
    for (int i = 0; i < 4; ++i) diff[i].prepare ((int) (diffMs[i] * msToS) + 4);
    for (int i = 0; i < N; ++i)
    {
        lines[i].prepare ((int) (baseMs[2][i] * 1.45f * msToS) + 64);
        lfoPhase[i] = (float) i * 0.79f;
        lfoInc[i] = (float) (2.0 * dsp::pi * (0.3 + 0.09 * i) / fs);
    }
    sizeSm.prepare (fs, 200.0, sub); preSm.prepare (fs, 50.0, sub);
    sizeSm.reset ((float) params.value (size)); preSm.reset ((float) params.value (predelay));
    mixRamp.prepare (fs, 20.0); inRamp.prepare (fs, 20.0); widthRamp.prepare (fs, 20.0);
    mixRamp.reset ((float) params.value (mix) * 0.01f); inRamp.reset (1.0f); widthRamp.reset ((float) params.value (width) * 0.01f);
    monoLoF.setCutoff (fs, 150.0);
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void CoronaProcessor::reset()
{
    pre.reset(); er.reset();
    for (auto& d : diff) d.reset();
    for (int i = 0; i < N; ++i) { lines[i].reset(); dampF[i].reset(); fb[i] = 0; }
    for (auto& b : loCutF) b.reset();
    for (auto& b : hiCutF) b.reset();
    monoLoF.reset();
}

double CoronaProcessor::getTailSeconds() const
{
    if (params.on (freeze)) return 3600.0;
    return params.value (decay) * 1.5 + params.value (predelay) * 0.001;
}

void CoronaProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    const int t = params.index (type_);
    const bool frz = params.on (freeze), useMod = params.on (mod), mono = params.on (monoLo), wetOnly = params.on (wet);
    const double rt60 = juce::jmax (0.1, params.value (decay));
    const float dampFc = (float) (18000.0 * std::pow (1500.0 / 18000.0, params.value (damp) * 0.01));
    for (auto& d : dampF) d.setCutoff (fs, frz ? 20000.0 : dampFc);

    if (! params.off (loCut)) for (auto& b : loCutF) b.highpass (fs, params.value (loCut), 0.7071);
    if (! params.off (hiCut)) for (auto& b : hiCutF) b.lowpass (fs, juce::jmin (fs * 0.45, params.value (hiCut)), 0.7071);
    const bool useLo = ! params.off (loCut), useHi = ! params.off (hiCut);

    mixRamp.set (wetOnly ? 1.0f : (float) params.value (mix) * 0.01f);
    inRamp.set (frz ? 0.0f : 1.0f);
    widthRamp.set ((float) params.value (width) * 0.01f);
    const float diffG = t == 1 ? 0.75f : 0.6f;
    const float modDepth = useMod ? (float) (0.0004 * fs) : 0.0f;

    for (int start = 0; start < n; start += sub)
    {
        const int len = juce::jmin (sub, n - start);
        const float sz = 0.4f + sizeSm.tick ((float) params.value (size) * 0.01f);
        const float preS = preSm.tick ((float) params.value (predelay)) * (float) (fs * 0.001);
        for (int i = 0; i < N; ++i)
        {
            lineLen[i] = baseMs[t][i] * sz * (float) (fs * 0.001);
            fb[i] = frz ? 1.0f : (float) std::pow (10.0, -3.0 * lineLen[i] / (rt60 * fs));
        }

        for (int s = start; s < start + len; ++s)
        {
            const float dryL = ch[0][s], dryR = ch[1][s];
            const float inG = inRamp.next();
            const float x = 0.5f * (dryL + dryR) * inG;
            pre.push (x);
            float d = pre.readLinear (juce::jmax (0.0f, preS));

            // reflexiones tempranas
            er.push (d);
            float erL = 0, erR = 0;
            if (t == 0) for (int k = 0; k < 8; ++k) { const float v = er.read ((int) (erRoom[k][0] * sz * fs * 0.001)) * erRoom[k][1]; (k & 1 ? erR : erL) += v; }
            if (t == 2) for (int k = 0; k < 6; ++k) { const float v = er.read ((int) (erHall[k][0] * sz * fs * 0.001)) * erHall[k][1]; (k & 1 ? erR : erL) += v; }

            // difusion de entrada: 4 all-pass
            for (int k = 0; k < 4; ++k)
            {
                const float delayed = diff[k].read ((int) (diffMs[k] * fs * 0.001) - 1);
                const float v = d + diffG * delayed;
                diff[k].push (v);
                d = delayed - diffG * v;
            }

            // FDN 8x8
            float y[N], sum = 0;
            for (int i = 0; i < N; ++i)
            {
                float len_ = lineLen[i];
                if (modDepth > 0) { lfoPhase[i] += lfoInc[i]; if (lfoPhase[i] > 6.2831853f) lfoPhase[i] -= 6.2831853f; len_ += modDepth * std::sin (lfoPhase[i]); }
                y[i] = dampF[i].lp (lines[i].readLinear (len_)) * fb[i];
                sum += y[i];
            }
            const float hh = 2.0f / N * sum;
            for (int i = 0; i < N; ++i)
                lines[i].push (dsp::sanitize (y[i] - hh + (i & 1 ? -d : d) * 0.35f));

            float wl = (y[0] + y[2] + y[4] + y[6]) * 0.5f + erL * 0.6f;
            float wr = (y[1] + y[3] + y[5] + y[7]) * 0.5f + erR * 0.6f;
            if (useLo) { wl = loCutF[0].process (wl); wr = loCutF[1].process (wr); }
            if (useHi) { wl = hiCutF[0].process (wl); wr = hiCutF[1].process (wr); }

            // WIDTH (M/S) y MONO LO
            float m = 0.5f * (wl + wr), sd = 0.5f * (wl - wr) * widthRamp.next();
            if (mono) sd = monoLoF.hp (sd);
            wl = m + sd; wr = m - sd;

            const float mx = mixRamp.next();
            ch[0][s] = dsp::sanitize (dryL * (1.0f - mx) + wl * mx);
            ch[1][s] = dsp::sanitize (dryR * (1.0f - mx) + wr * mx);
        }
    }
    for (auto& b : loCutF) b.sanitizeState();
    for (auto& b : hiCutF) b.sanitizeState();
    outMeter.process (io, n);
}

void CoronaProcessor::getMeters (MeterFrame& f) { fillLevels (inMeter, outMeter, f); }
} // namespace rs
