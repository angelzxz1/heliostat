#include "Twilight.h"

namespace rs
{
double TwilightProcessor::syncedMs (double bpm, int divIndex) noexcept
{
    const double beat = 60000.0 / juce::jlimit (20.0, 400.0, bpm);
    switch (divIndex)
    {
        case 0:  return beat;          // 1/4
        case 1:  return beat * 0.5;    // 1/8
        default: return beat * 0.75;   // 1/8 con puntillo
    }
}

void TwilightProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    for (auto& l : line) l.prepare ((int) (fs * 3.05) + 16);   // 2 s + sincronia lenta + modulacion
    for (auto& b : dcBlock) b.highpass (fs, 20.0, 0.7071);
    timeCoef = dsp::coefForMs (90.0, fs);  // el cambio de tiempo se desliza como una cinta
    timeSm = (float) (params.value (time) * 0.001 * fs);
    fbRamp.prepare (fs, 20.0); mixRamp.prepare (fs, 20.0);
    fbRamp.reset ((float) params.value (feedback) * 0.01f);
    mixRamp.reset ((float) params.value (mix) * 0.01f);
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void TwilightProcessor::reset()
{
    for (int c = 0; c < 2; ++c) { line[c].reset(); toneF[c].reset(); tapeF[c].reset(); dcBlock[c].reset(); }
    wowPh = flutPh = drift = driftTarget = 0;
}

double TwilightProcessor::getTailSeconds() const
{
    const double fbk = juce::jmin (0.99, params.value (feedback) * 0.01);
    const double t = lastTimeMs * 0.001;
    if (fbk <= 0.001) return t;
    return t * juce::jmin (60.0, std::log (0.001) / std::log (fbk)) + t;
}

void TwilightProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext& ctx)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    const bool synced = params.on (sync), pp = params.on (ppong), tapeOn = params.on (tape), wetOnly = params.on (wet);
    const double ms = synced ? syncedMs (ctx.bpm, params.index (div)) : params.value (time);
    lastTimeMs = (float) ms;
    const float targetSamples = (float) juce::jlimit (1.0, (double) line[0].capacity() - 8.0, ms * 0.001 * fs);
    const float wowAmt = (float) params.value (wow) * 0.01f;
    for (auto& f : toneF) f.setCutoff (fs, params.value (tone));
    for (auto& f : tapeF) f.setCutoff (fs, 9000.0);
    fbRamp.set ((float) params.value (feedback) * 0.01f);
    mixRamp.set (wetOnly ? 1.0f : (float) params.value (mix) * 0.01f);
    const float wowInc = (float) (2 * dsp::pi * 0.5 / fs), flutInc = (float) (2 * dsp::pi * 6.0 / fs);

    for (int i = 0; i < n; ++i)
    {
        timeSm = targetSamples + timeCoef * (timeSm - targetSamples);
        // wow 0.5 Hz + flutter 6 Hz, con deriva aleatoria
        wowPh += wowInc; if (wowPh > 6.2831853f) wowPh -= 6.2831853f;
        flutPh += flutInc; if (flutPh > 6.2831853f) flutPh -= 6.2831853f;
        if (--driftCount <= 0) { driftTarget = rng.nextFloat() * 2 - 1; driftCount = (int) (fs * 0.25); }
        drift += (driftTarget - drift) * 0.00005f;
        const float modMs = wowAmt * (2.2f * std::sin (wowPh) * (1.0f + 0.3f * drift) + 0.25f * std::sin (flutPh));
        const float d = juce::jmax (2.0f, timeSm + modMs * (float) (fs * 0.001));

        const float fbk = fbRamp.next(), mx = mixRamp.next();
        float tapL = line[0].readHermite (d), tapR = line[1].readHermite (d);

        // lazo: TONE, TAPE (saturacion suave + perdida de agudos)
        float fl = toneF[0].lp (tapL), fr = toneF[1].lp (tapR);
        if (tapeOn) { fl = dsp::softClip (tapeF[0].lp (fl) * 1.2f) / 1.2f; fr = dsp::softClip (tapeF[1].lp (fr) * 1.2f) / 1.2f; }
        else        { fl = juce::jlimit (-2.0f, 2.0f, fl);  fr = juce::jlimit (-2.0f, 2.0f, fr); }
        fl = dcBlock[0].process (fl); fr = dcBlock[1].process (fr);

        const float inL = ch[0][i], inR = ch[1][i];
        if (pp)
        {   // ping-pong: entrada mono al canal izquierdo, la realimentacion cruza
            line[0].push (dsp::sanitize (0.5f * (inL + inR) + fr * fbk));
            line[1].push (dsp::sanitize (fl * fbk));
        }
        else
        {
            line[0].push (dsp::sanitize (inL + fl * fbk));
            line[1].push (dsp::sanitize (inR + fr * fbk));
        }
        ch[0][i] = dsp::sanitize (inL * (1.0f - mx) + tapL * mx);
        ch[1][i] = dsp::sanitize (inR * (1.0f - mx) + tapR * mx);
    }
    for (auto& b : dcBlock) b.sanitizeState();
    outMeter.process (io, n);
}

void TwilightProcessor::getMeters (MeterFrame& f) { fillLevels (inMeter, outMeter, f); }
} // namespace rs
