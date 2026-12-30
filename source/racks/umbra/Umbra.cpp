#include "Umbra.h"

namespace rs
{
namespace
{
struct Range { double hp, lp; };
constexpr Range ranges[] = { { 30.0, 220.0 }, { 70.0, 550.0 }, { 150.0, 1300.0 } };   // BASS, GTR, HIGH
}

void UmbraProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    for (auto* r : { &dryR, &s1R, &s2R, &upR }) r->prepare (fs, 20.0);
    dryR.reset ((float) params.value (dry) * 0.01f);
    s1R.reset ((float) params.value (sub1) * 0.01f);
    s2R.reset ((float) params.value (sub2) * 0.01f);
    upR.reset ((float) params.value (up) * 0.01f);
    toneSm.prepare (fs, 40.0, 32); toneSm.reset ((float) params.value (tone));
    upLp.lowpass (fs, 3000.0, 0.7071);
    upDc.setCutoff (fs, 40.0);
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void UmbraProcessor::reset()
{
    for (auto* b : { &trackHp, &trackLp1, &trackLp2, &upHp, &upLp, &toneLp1, &toneLp2 }) b->reset();
    upDc.reset();
    env = 0; gateG = 0; high = false; ff1 = ff2 = 1.0f;
    lastRange = -1;
}

void UmbraProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* L = io.getWritePointer (0);
    float* R = io.getWritePointer (1);
    const int rg = params.index (range);
    if (rg != lastRange)
    {
        const auto& r = ranges[juce::jlimit (0, 2, rg)];
        trackHp.highpass (fs, r.hp, 0.7071);
        trackLp1.lowpass (fs, r.lp, 0.5412);   // Butterworth de 4o orden
        trackLp2.lowpass (fs, r.lp, 1.3066);
        upHp.highpass (fs, r.hp, 0.7071);
        lastRange = rg;
    }
    dryR.set ((float) params.value (dry) * 0.01f);
    s1R.set ((float) params.value (sub1) * 0.01f);
    s2R.set ((float) params.value (sub2) * 0.01f);
    upR.set ((float) params.value (up) * 0.01f);
    const double tf = toneSm.tick ((float) params.value (tone));
    toneLp1.lowpass (fs, tf, 0.5412); toneLp2.lowpass (fs, tf, 1.3066);
    const bool useGate = params.on (gate), sq = params.on (square);
    const float att = dsp::coefForMs (1.0, fs), rel = dsp::coefForMs (60.0, fs), gCoef = dsp::coefForMs (8.0, fs);
    const float gateTh = dbToGain (-50.0);

    for (int i = 0; i < n; ++i)
    {
        const float m = 0.5f * (L[i] + R[i]);
        const float xf = trackLp2.process (trackLp1.process (trackHp.process (m)));
        const float a = std::abs (xf);
        env = a > env ? att * env + (1 - att) * a : rel * env + (1 - rel) * a;

        // comparador con histeresis relativa a la envolvente: un flanco de subida por ciclo
        const float th = 0.3f * env;
        if (! high && xf > th)
        {
            high = true;
            ff1 = -ff1;
            if (ff1 > 0.0f) ff2 = -ff2;   // el segundo divisor cambia en cada flanco de subida del primero
        }
        else if (high && xf < -th) high = false;

        gateG = gCoef * gateG + (1 - gCoef) * (! useGate || env > gateTh ? 1.0f : 0.0f);
        float o1 = sq ? ff1 * env : ff1 * xf;
        float o2 = sq ? ff2 * env : ff2 * xf;
        const float subs = toneLp2.process (toneLp1.process (s1R.next() * o1 + s2R.next() * o2)) * gateG;

        const float xu = upLp.process (upHp.process (m));
        const float octUp = upDc.hp (std::abs (xu)) * 1.5f * upR.next();

        const float d = dryR.next();
        L[i] = dsp::sanitize (d * L[i] + subs + octUp);
        R[i] = dsp::sanitize (d * R[i] + subs + octUp);
    }
    for (auto* b : { &trackHp, &trackLp1, &trackLp2, &upHp, &upLp, &toneLp1, &toneLp2 }) b->sanitizeState();
    env = dsp::sanitize (env);
    outMeter.process (io, n);
}

void UmbraProcessor::getMeters (MeterFrame& f) { fillLevels (inMeter, outMeter, f); }
} // namespace rs
