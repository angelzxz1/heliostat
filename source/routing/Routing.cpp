#include "Routing.h"

namespace rs
{
void LRCrossover::setup (double f, int slopeIndex)
{
    // LR2 = Q 0.5 (1 seccion); LR4 = Butterworth2 al cuadrado; LR8 = Butterworth4 al cuadrado
    static const double q4[] = { 0.5411961, 1.3065630 };
    double qs[4] {};
    switch (slopeIndex)
    {
        case 0:  sections = 1; qs[0] = 0.5; invertHigh = true; break;
        case 1:  sections = 2; qs[0] = qs[1] = 0.70710678; invertHigh = false; break;
        default: sections = 4; qs[0] = q4[0]; qs[1] = q4[1]; qs[2] = q4[0]; qs[3] = q4[1]; invertHigh = false; break;
    }
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < sections; ++i)
        {
            lp[c][i].lowpass (fs, f, qs[i]);
            hp[c][i].highpass (fs, f, qs[i]);
        }
}

//==============================================================================
void PrismProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    xo.prepare (fs);
    freqSm.prepare (fs, 50.0, 32);
    freqSm.reset ((float) params.value (freq));
    lastSlope = params.index (slope);
    xo.setup (freqSm.cur, lastSlope);
    for (auto* r : { &trimR, &gA, &gB }) r->prepare (fs, 20.0);
    trimR.reset (dbToGain (params.value (trim)));
    gA.reset (1.0f); gB.reset (1.0f);
    inMeter.prepare (fs);
}

void PrismProcessor::reset() { xo.reset(); }

void PrismProcessor::split (const juce::AudioBuffer<float>& in, juce::AudioBuffer<float>& a, juce::AudioBuffer<float>& b, int n)
{
    const auto md = currentMode();
    const bool sw = params.on (swap);
    trimR.set (dbToGain (params.value (trim)));
    auto sendGain = [this] (int sendP, int phP) { return (params.off (sendP) ? 0.0f : dbToGain (params.value (sendP))) * (params.on (phP) ? -1.0f : 1.0f); };
    gA.set (sendGain (sendA, phaseA));
    gB.set (sendGain (sendB, phaseB));
    const int sl = params.index (slope);

    const float* L = in.getReadPointer (0);
    const float* R = in.getReadPointer (1);
    float* aL = a.getWritePointer (0); float* aR = a.getWritePointer (1);
    float* bL = b.getWritePointer (0); float* bR = b.getWritePointer (1);

    for (int start = 0; start < n; start += 32)
    {
        const int len = juce::jmin (32, n - start);
        const float f = freqSm.tick ((float) params.value (freq));
        if (md == SplitMode::band || sl != lastSlope) { if (sl != lastSlope) xo.reset(); lastSlope = sl; xo.setup (f, sl); }
        for (int i = start; i < start + len; ++i)
        {
            const float t = trimR.next();
            const float l = L[i] * t, r = R[i] * t;
            inMeter.add (0, l); inMeter.add (1, r);   // medidor de entrada despues de TRIM
            float al, ar, bl, br;
            switch (md)
            {
                case SplitMode::band:
                    xo.process (0, l, al, bl);
                    xo.process (1, r, ar, br);
                    break;
                case SplitMode::lr:
                    al = ar = l; bl = br = r;                 // mono dual
                    break;
                case SplitMode::ms:
                    al = ar = 0.5f * (l + r); bl = br = 0.5f * (l - r);
                    break;
                case SplitMode::full:
                default:
                    al = bl = l; ar = br = r;
                    break;
            }
            if (sw) { std::swap (al, bl); std::swap (ar, br); }
            const float ga = gA.next(), gb = gB.next();
            aL[i] = al * ga; aR[i] = ar * ga;
            bL[i] = bl * gb; bR[i] = br * gb;
        }
    }
    xo.sanitize();
    inMeter.commit();
}

void PrismProcessor::getMeters (MeterFrame& f)
{
    for (int c = 0; c < 2; ++c) { f.inPeak[c] = f.outPeak[c] = inMeter.takePeakDb (c); f.inRms[c] = f.outRms[c] = inMeter.rmsDb (c); }
}

//==============================================================================
void EquinoxProcessor::pathGains (const ParamBlock& p, float& ga, float& gb) noexcept
{
    const float bal = (float) p.value (balance);
    const bool sA = p.on (soloA), sB = p.on (soloB);
    const float la = p.off (levelA) ? 0.0f : dbToGain (p.value (levelA));
    const float lb = p.off (levelB) ? 0.0f : dbToGain (p.value (levelB));
    // ley de BALANCE del prototipo [Diseno]: gA = (1 - bal) * 2, gB = bal * 2
    ga = (p.on (muteA) || (sB && ! sA)) ? 0.0f : la * (1.0f - bal) * 2.0f;
    gb = (p.on (muteB) || (sA && ! sB)) ? 0.0f : lb * bal * 2.0f;
}

void EquinoxProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    const int maxAlign = (int) (0.0105 * fs) + 8;
    for (int c = 0; c < 2; ++c) { delayA[c].prepare (maxAlign); delayB[c].prepare (maxAlign); }
    for (auto* r : { &gainA, &gainB, &panAL, &panAR, &panBL, &panBR }) r->prepare (fs, 20.0);
    for (auto* r : { &phA, &phB }) r->prepare (fs, 5.0);
    float ga, gb; pathGains (params, ga, gb);
    gainA.reset (ga); gainB.reset (gb);
    phA.reset (params.on (phaseA) ? -1.0f : 1.0f); phB.reset (params.on (phaseB) ? -1.0f : 1.0f);
    float l, r;
    dsp::balanceGains ((float) params.value (panA) * 0.01f, l, r); panAL.reset (l); panAR.reset (r);
    dsp::balanceGains ((float) params.value (panB) * 0.01f, l, r); panBL.reset (l); panBR.reset (r);
    alignASm.prepare (fs, 50.0, 1); alignBSm.prepare (fs, 50.0, 1);
    alignASm.reset ((float) (params.value (alignA) * 0.001 * fs));
    alignBSm.reset ((float) (params.value (alignB) * 0.001 * fs));
    outMeter.prepare (fs);
    reset();
}

void EquinoxProcessor::reset()
{
    for (int c = 0; c < 2; ++c) { delayA[c].reset(); delayB[c].reset(); }
}

void EquinoxProcessor::mix (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, juce::AudioBuffer<float>& out, int n, SplitMode decode)
{
    float ga, gb; pathGains (params, ga, gb);
    gainA.set (ga); gainB.set (gb);
    phA.set (params.on (phaseA) ? -1.0f : 1.0f); phB.set (params.on (phaseB) ? -1.0f : 1.0f);
    float l, r;
    dsp::balanceGains ((float) params.value (panA) * 0.01f, l, r); panAL.set (l); panAR.set (r);
    dsp::balanceGains ((float) params.value (panB) * 0.01f, l, r); panBL.set (l); panBR.set (r);
    const float alA = (float) (params.value (alignA) * 0.001 * fs), alB = (float) (params.value (alignB) * 0.001 * fs);

    float* oL = out.getWritePointer (0); float* oR = out.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        const float dA = alignASm.tick (alA), dB = alignBSm.tick (alB);
        const float gA_ = gainA.next() * phA.next(), gB_ = gainB.next() * phB.next();
        float xaL = a.getSample (0, i), xaR = a.getSample (1, i), xbL = b.getSample (0, i), xbR = b.getSample (1, i);
        delayA[0].push (xaL); delayA[1].push (xaR); delayB[0].push (xbL); delayB[1].push (xbR);
        xaL = delayA[0].readLinear (dA); xaR = delayA[1].readLinear (dA);
        xbL = delayB[0].readLinear (dB); xbR = delayB[1].readLinear (dB);
        const float pal = panAL.next(), par = panAR.next(), pbl = panBL.next(), pbr = panBR.next();

        float yl, yr;
        if (decode == SplitMode::lr)
        {   // A vuelve al canal izquierdo y B al derecho
            yl = 0.5f * (xaL + xaR) * gA_;
            yr = 0.5f * (xbL + xbR) * gB_;
        }
        else if (decode == SplitMode::ms)
        {   // L = M + S, R = M - S
            const float m = 0.5f * (xaL + xaR) * gA_, s = 0.5f * (xbL + xbR) * gB_;
            yl = m + s; yr = m - s;
        }
        else
        {
            yl = xaL * gA_ * pal + xbL * gB_ * pbl;
            yr = xaR * gA_ * par + xbR * gB_ * pbr;
        }
        oL[i] = dsp::sanitize (yl); oR[i] = dsp::sanitize (yr);
    }
    outMeter.process (out, n);
}

void EquinoxProcessor::getMeters (MeterFrame& f)
{
    for (int c = 0; c < 2; ++c) { f.inPeak[c] = f.outPeak[c] = outMeter.takePeakDb (c); f.inRms[c] = f.outRms[c] = outMeter.rmsDb (c); }
}
} // namespace rs
