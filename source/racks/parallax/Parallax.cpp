#include "Parallax.h"

namespace rs
{
void ParallaxProcessor::prepare (double sampleRate, int maxBlock, int)
{
    fs = sampleRate;
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (1, maxBlock), 2 };
    using LR = juce::dsp::LinkwitzRileyFilterType;
    for (auto* f : { &split[0], &split[1], &split[2] }) { f->prepare (spec); f->setType (LR::lowpass); }
    for (auto* f : { &apLow2, &apLow3, &apMid3 }) { f->prepare (spec); f->setType (LR::allpass); }
    for (int i = 0; i < 3; ++i) { xoSm[i].prepare (fs, 60.0, sub); xoSm[i].reset ((float) params.value (x1 + i)); }
    const float f[3] = { xoSm[0].cur, xoSm[1].cur, xoSm[2].cur };
    updateCrossovers (f);

    bassSm.prepare (fs, 50.0, sub);
    bassSm.reset (params.off (monoBass) ? 60.0f : (float) params.value (monoBass));

    // SPACE: copia del medio 11 ms despues, solo 300 Hz - 7 kHz (sin graves que ensucien ni agudos asperos)
    spaceDelay = juce::roundToInt (0.011 * fs);
    spaceDl.prepare (spaceDelay + 4);
    spaceHp.highpass (fs, 300.0, 0.7071);
    spaceLp.lowpass (fs, 7000.0, 0.7071);

    const bool anySolo = params.on (soloLo) || params.on (soloLm) || params.on (soloHm) || params.on (soloHi);
    for (int b = 0; b < numBands; ++b)
    {
        widthR[b].prepare (fs, 20.0); widthR[b].reset ((float) params.value (widthLo + b) * 0.01f);
        bandOn[b].prepare (fs, 10.0); bandOn[b].reset (! anySolo || params.on (soloLo + b) ? 1.0f : 0.0f);
    }
    spaceR.prepare (fs, 20.0); spaceR.reset (anySolo ? 0.0f : (float) params.value (space) * 0.01f);
    sideR.prepare (fs, 10.0);  sideR.reset (params.on (side) ? 1.0f : 0.0f);
    float gl, gr; dsp::balanceGains ((float) params.value (balance) * 0.01f, gl, gr);
    glR.prepare (fs, 20.0); glR.reset (gl);
    grR.prepare (fs, 20.0); grR.reset (gr);
    outR.prepare (fs, 20.0); outR.reset (dbToGain (params.value (output)));
    corrCoef = std::exp (-1.0 / (0.3 * fs));
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void ParallaxProcessor::reset()
{
    for (auto* f : { &split[0], &split[1], &split[2], &apLow2, &apLow3, &apMid3 }) f->reset();
    for (auto& b : bassHp) b.reset();
    spaceHp.reset(); spaceLp.reset(); spaceDl.reset();
    eLR = eLL = eRR = 0;
    corrOut.store (0.0f);
}

void ParallaxProcessor::updateCrossovers (const float f[3])
{
    // ordenados y con al menos media octava entre cruces (como Nebula)
    const float f1 = juce::jlimit (20.0f, 2000.0f, f[0]);
    const float f2 = juce::jlimit (f1 * 1.414f, 16000.0f, f[1]);
    const float f3 = juce::jlimit (f2 * 1.414f, (float) (fs * 0.45), f[2]);
    split[0].setCutoffFrequency (f1); split[1].setCutoffFrequency (f2); split[2].setCutoffFrequency (f3);
    apLow2.setCutoffFrequency (f2); apLow3.setCutoffFrequency (f3); apMid3.setCutoffFrequency (f3);
}

void ParallaxProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* L = io.getWritePointer (0);
    float* R = io.getWritePointer (1);

    const bool anySolo = params.on (soloLo) || params.on (soloLm) || params.on (soloHm) || params.on (soloHi);
    for (int b = 0; b < numBands; ++b)
    {
        widthR[b].set ((float) params.value (widthLo + b) * 0.01f);
        bandOn[b].set (! anySolo || params.on (soloLo + b) ? 1.0f : 0.0f);
    }
    spaceR.set (anySolo ? 0.0f : (float) params.value (space) * 0.01f);
    sideR.set (params.on (side) ? 1.0f : 0.0f);
    float gl, gr; dsp::balanceGains ((float) params.value (balance) * 0.01f, gl, gr);
    glR.set (gl); grR.set (gr);
    outR.set (dbToGain (params.value (output)));
    const bool bassOn = ! params.off (monoBass);
    const float cc = (float) corrCoef;

    for (int start = 0; start < n; start += sub)
    {
        const int len = juce::jmin (sub, n - start);
        float xf[3];
        for (int k = 0; k < 3; ++k) xf[k] = xoSm[k].tick ((float) params.value (x1 + k));
        updateCrossovers (xf);
        if (bassOn)
        {
            const double fb = bassSm.tick ((float) params.value (monoBass));
            for (auto& b : bassHp) b.highpass (fs, fb, 0.7071);
        }

        for (int i = start; i < start + len; ++i)
        {
            const float m = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]);
            float band[numBands][2];
            const float x[2] = { m, s };
            for (int c = 0; c < 2; ++c)
            {
                float lo, hi1, m1, hi2, m2, hi3;
                split[0].processSample (c, x[c], lo, hi1);
                lo = apLow3.processSample (c, apLow2.processSample (c, lo));
                split[1].processSample (c, hi1, m1, hi2);
                m1 = apMid3.processSample (c, m1);
                split[2].processSample (c, hi2, m2, hi3);
                band[0][c] = lo; band[1][c] = m1; band[2][c] = m2; band[3][c] = hi3;
            }

            float ym = 0, ys = 0;
            for (int b = 0; b < numBands; ++b)
            {
                const float on = bandOn[b].next();
                ym += on * band[b][0];
                ys += on * widthR[b].next() * band[b][1];
            }

            // SPACE: solo entra en el lado -> la suma mono no cambia
            spaceDl.push (m);
            ys += spaceR.next() * 0.5f * spaceLp.process (spaceHp.process (spaceDl.read (spaceDelay)));

            if (bassOn) ys = bassHp[1].process (bassHp[0].process (ys));

            const float sd = sideR.next(), g = outR.next();
            float l = (ym + ys) * glR.next(), r = (ym - ys) * grR.next();
            l += sd * (ys - l); r += sd * (ys - r);              // SIDE: el lado en los dos canales
            L[i] = dsp::sanitize (l * g);
            R[i] = dsp::sanitize (r * g);

            eLR = cc * eLR + (1.0f - cc) * (double) L[i] * R[i];
            eLL = cc * eLL + (1.0f - cc) * (double) L[i] * L[i];
            eRR = cc * eRR + (1.0f - cc) * (double) R[i] * R[i];
        }
    }
    for (auto* f : { &split[0], &split[1], &split[2], &apLow2, &apLow3, &apMid3 }) f->snapToZero();
    for (auto& b : bassHp) b.sanitizeState();
    spaceHp.sanitizeState(); spaceLp.sanitizeState();

    const double den = std::sqrt (eLL * eRR);
    corrOut.store (den > 1.0e-10 ? (float) juce::jlimit (-1.0, 1.0, eLR / den) : 0.0f, std::memory_order_relaxed);
    if (den <= 1.0e-10) eLR = eLL = eRR = 0;              // sin senal: no arrastrar restos subnormales
    outMeter.process (io, n);
}

void ParallaxProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
    f.extra[0] = corrOut.load (std::memory_order_relaxed);
}
} // namespace rs
