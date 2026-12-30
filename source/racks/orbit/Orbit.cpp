#include "Orbit.h"

namespace rs
{
float OrbitProcessor::lfoShape (double ph, float s) noexcept
{
    const float sn = (float) std::sin (2.0 * dsp::pi * ph);
    const float tri = (float) (2.0 / dsp::pi) * std::asin (juce::jlimit (-1.0f, 1.0f, sn));
    if (s <= 0.5f) return sn + (tri - sn) * (2.0f * s);
    static const float norm = 1.0f / std::tanh (5.0f);
    const float sq = std::tanh (5.0f * sn) * norm;
    return tri + (sq - tri) * (2.0f * s - 1.0f);
}

double OrbitProcessor::syncBeats (float pos) noexcept
{
    static const double beats[] = { 8.0, 4.0, 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 0.125 };
    return beats[juce::jlimit (0, 7, (int) (pos * 8.0f))];
}

void OrbitProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    for (auto& d : dl) d.prepare ((int) (0.012 * fs) + 8);
    for (auto* r : { &depthR, &fbR, &manR, &mixR, &outR, &spreadR, &shapeR }) r->prepare (fs, 20.0);
    depthR.reset ((float) params.value (depth) * 0.01f);
    fbR.reset ((float) params.value (feedback) * 0.01f);
    manR.reset ((float) params.value (manual) * 0.01f);
    mixR.reset (params.on (wet) ? 1.0f : (float) params.value (mix) * 0.01f);
    outR.reset (dbToGain (params.value (output)));
    spreadR.reset ((float) params.value (spread) / 360.0f);
    shapeR.reset ((float) params.value (shape) * 0.01f);
    typeFade.prepare (fs, 8.0); typeFade.reset (1.0f);
    for (auto& h : harmSplit) h.setCutoff (fs, 200.0 * std::pow (10.0, (double) manR.cur));
    curType = params.index (type_) * 2 + (params.on (stages) ? 1 : 0);
    phase = 0;
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void OrbitProcessor::reset()
{
    for (auto& d : dl) d.reset();
    for (auto& s : ap) std::fill (std::begin (s), std::end (s), 0.0f);
    fbState[0] = fbState[1] = 0;
    for (auto& h : harmSplit) h.reset();
}

void OrbitProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext& ctx)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };

    double hz;
    if (params.on (sync))
    {
        const double beats = syncBeats (params.pos (rate));
        hz = juce::jlimit (20.0, 400.0, ctx.bpm) / 60.0 / beats;
        if (ctx.isPlaying) { const double p = ctx.ppqPosition / beats; phase = p - std::floor (p); }   // anclado al compas
    }
    else hz = params.value (rate);
    const double inc = hz / fs;

    depthR.set ((float) params.value (depth) * 0.01f);
    fbR.set ((float) params.value (feedback) * 0.01f);
    manR.set ((float) params.value (manual) * 0.01f);
    mixR.set (params.on (wet) ? 1.0f : (float) params.value (mix) * 0.01f);
    outR.set (dbToGain (params.value (output)));
    spreadR.set ((float) params.value (spread) / 360.0f);
    shapeR.set ((float) params.value (shape) * 0.01f);
    const bool harmonic = params.on (harm);
    const int wantType = params.index (type_) * 2 + (params.on (stages) ? 1 : 0);
    typeFade.set (wantType != curType ? 0.0f : 1.0f);
    const float msToS = (float) (fs * 0.001), nyq = (float) (fs * 0.45);

    for (int i = 0; i < n; ++i)
    {
        // cambio de TYPE / etapas: el efecto baja en 8 ms, se cambia con estados limpios y vuelve a subir
        if (curType != wantType && ! typeFade.smoothing() && typeFade.cur <= 0.0f)
        {
            curType = wantType; reset(); typeFade.set (1.0f);
        }
        const float tf = typeFade.next();
        const int t = curType / 2, nStages = (curType & 1) ? 8 : 4;

        phase += inc; if (phase >= 1.0) phase -= 1.0;
        const float dep = depthR.next(), fb = fbR.next() * 0.95f, man = manR.next(), mx = mixR.next() * tf;
        const float g = outR.next(), spr = spreadR.next(), shp = shapeR.next();
        if (t == tremolo && harmonic && (i & 31) == 0)   // cruce de HARMONIC: 200 Hz - 2 kHz
            for (auto& h : harmSplit) h.setCutoff (fs, 200.0 * std::pow (10.0, (double) man));

        for (int c = 0; c < 2; ++c)
        {
            double ph = phase + (c == 1 ? spr : 0.0f); if (ph >= 1.0) ph -= 1.0;
            const float lfo = lfoShape (ph, shp);
            const float x = ch[c][i];
            float y = x;
            switch (t)
            {
                case phaser:
                {
                    // MANUAL 80 Hz - 5 kHz; DEPTH barre hasta +-3 octavas alrededor
                    const float fc = juce::jlimit (20.0f, nyq, 80.0f * std::pow (62.5f, man) * std::exp2 (3.0f * dep * lfo));
                    const float tn = std::tan ((float) dsp::pi * fc / (float) fs);
                    const float a = (tn - 1.0f) / (tn + 1.0f);
                    float v = x + fb * fbState[c];
                    for (int k = 0; k < nStages; ++k)
                    {
                        const float o = a * v + ap[c][k];
                        ap[c][k] = v - a * o;
                        v = o;
                    }
                    fbState[c] = dsp::sanitize (v);
                    y = v;
                    break;
                }
                case flanger:
                {
                    // MANUAL fija el retardo minimo (0.1 - 5 ms); DEPTH agrega hasta 5 ms de barrido
                    const float d = ((0.1f + 4.9f * man) + 5.0f * dep * (0.5f + 0.5f * lfo)) * msToS;
                    const float tap = dl[c].readHermite (d);
                    dl[c].push (dsp::sanitize (x + fb * tap));
                    y = tap;
                    break;
                }
                default:   // tremolo
                {
                    if (! harmonic) { y = x * (1.0f - dep * 0.5f * (1.0f - lfo)); break; }
                    const float lo = harmSplit[c].lp (x), hi = x - lo;
                    y = lo * (1.0f - dep * 0.5f * (1.0f - lfo)) + hi * (1.0f - dep * 0.5f * (1.0f + lfo));
                    break;
                }
            }
            ch[c][i] = dsp::sanitize ((x + (y - x) * mx) * g);
        }
    }
    for (auto& s : ap) for (auto& v : s) v = dsp::sanitize (v);
    lastLfo.store (lfoShape (phase, shapeR.cur), std::memory_order_relaxed);
    outMeter.process (io, n);
}

void OrbitProcessor::getMeters (MeterFrame& f)
{
    fillLevels (inMeter, outMeter, f);
    f.extra[0] = lastLfo.load (std::memory_order_relaxed);
}
} // namespace rs
