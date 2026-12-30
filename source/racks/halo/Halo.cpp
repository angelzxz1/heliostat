#include "Halo.h"

namespace rs
{
void HaloProcessor::prepare (double sampleRate, int, int)
{
    fs = sampleRate;
    for (auto* r : { &gainR, &panL, &panR, &widthR }) r->prepare (fs, 20.0);
    for (auto* r : { &monoR, &phL, &phR, &swapR }) r->prepare (fs, 5.0);   // escalonados: fundido de 5 ms
    gainR.reset (dbToGain (params.value (gain)));
    float gl, gr; dsp::balanceGains ((float) params.value (pan) * 0.01f, gl, gr);
    panL.reset (gl); panR.reset (gr);
    widthR.reset ((float) params.value (width) * 0.01f);
    monoR.reset (params.on (mono) ? 1.0f : 0.0f);
    phL.reset (params.on (phaseL) ? -1.0f : 1.0f);
    phR.reset (params.on (phaseR) ? -1.0f : 1.0f);
    swapR.reset (params.on (swap) ? 1.0f : 0.0f);
    bassSm.prepare (fs, 50.0, 32);
    bassSm.reset (params.off (monoBass) ? 10.0f : (float) params.value (monoBass));
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void HaloProcessor::reset() { sideHp.reset(); }

void HaloProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* L = io.getWritePointer (0);
    float* R = io.getWritePointer (1);
    gainR.set (dbToGain (params.value (gain)));
    float gl, gr; dsp::balanceGains ((float) params.value (pan) * 0.01f, gl, gr);
    panL.set (gl); panR.set (gr);
    widthR.set ((float) params.value (width) * 0.01f);
    monoR.set (params.on (mono) ? 1.0f : 0.0f);
    phL.set (params.on (phaseL) ? -1.0f : 1.0f);
    phR.set (params.on (phaseR) ? -1.0f : 1.0f);
    swapR.set (params.on (swap) ? 1.0f : 0.0f);
    const bool bassOn = ! params.off (monoBass);

    for (int start = 0; start < n; start += 32)
    {
        const int len = juce::jmin (32, n - start);
        if (bassOn) sideHp.highpass (fs, bassSm.tick ((float) params.value (monoBass)), 0.7071);
        for (int i = start; i < start + len; ++i)
        {
            const float g = gainR.next();
            float l = L[i] * g * phL.next(), r = R[i] * g * phR.next();
            const float sw = swapR.next();
            const float l2 = l + sw * (r - l), r2 = r + sw * (l - r);
            float m = 0.5f * (l2 + r2), s = 0.5f * (l2 - r2) * widthR.next();
            if (bassOn) s = sideHp.process (s);          // por debajo de MONO BASS el lado se elimina
            s *= 1.0f - monoR.next();                     // MONO tiene prioridad sobre WIDTH
            L[i] = dsp::sanitize ((m + s) * panL.next());
            R[i] = dsp::sanitize ((m - s) * panR.next());
        }
    }
    sideHp.sanitizeState();
    outMeter.process (io, n);
}

void HaloProcessor::getMeters (MeterFrame& f) { fillLevels (inMeter, outMeter, f); }
} // namespace rs
