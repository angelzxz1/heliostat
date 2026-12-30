#include "Vulcan.h"

namespace rs
{
float VulcanProcessor::driveGain (int mode, float d) noexcept
{
    d = juce::jlimit (0.0f, 1.0f, d);
    switch (mode)
    {
        case boost: return dbToGain (20.0f * d);          // 0 … +20 dB
        case od:    return dbToGain (6.0f + 36.0f * d);   // +6 … +42 dB (solo sobre 720 Hz)
        case dist:  return dbToGain (12.0f + 42.0f * d);  // +12 … +54 dB
        default:    return dbToGain (18.0f + 36.0f * d);  // fuzz: +18 … +54 dB
    }
}

float VulcanProcessor::shape (int mode, float x, float b) noexcept
{
    switch (mode)
    {
        case boost:   // limpio hasta cerca de 0 dBFS
        {
            const float y = x + 0.3f * b * x * x;          // BIAS: un poco de segundo armonico
            return y / std::sqrt (1.0f + 0.25f * y * y);
        }
        case od:      // diodos en la realimentacion: rodilla suave
            return std::tanh (x + 0.35f * b) - std::tanh (0.35f * b);
        case dist:    // diodos a masa: rodilla dura
        {
            const float y = x + 0.5f * b;
            const float a = std::abs (y);
            return std::copysign (a / std::pow (1.0f + std::pow (a, 5.0f), 0.2f), y) - 0.5f * b / std::pow (1.0f + std::pow (0.5f * b, 5.0f), 0.2f);
        }
        default:      // fuzz: el semiciclo negativo recorta mucho antes; BIAS sube el umbral de corte (sputter)
        {
            const float y = x + 0.6f * b;
            const float pos = std::tanh (y);
            const float neg = 0.55f * std::tanh (y / 0.55f);
            float out = y >= 0.0f ? pos : neg;
            const float gateTh = 0.45f * b;                // con mucho BIAS las senales chicas se cortan
            const float a = std::abs (x);
            if (a < gateTh) out *= a / gateTh;
            return out;
        }
    }
}

void VulcanProcessor::prepare (double sampleRate, int block, int)
{
    fs = sampleRate;
    maxBlock = juce::jmax (1, block);
    os = std::make_unique<juce::dsp::Oversampling<float>> (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    os->initProcessing ((size_t) maxBlock);
    latency = (int) std::lround (os->getLatencyInSamples());
    dryBuf.setSize (2, maxBlock);
    for (int c = 0; c < 2; ++c)
    {
        dryDelay[c].prepare (latency + 8);
        dcBlock[c].setCutoff (fs, 10.0);
        odSplit[c].highpass (fs, 720.0, 0.7071);
        midPk[c].peak (fs, 800.0, 0.8, 6.0);
        brightSh[c].highShelf (fs, 3000.0, 0.7, 5.0);
    }
    driveR.prepare (fs, 20.0); levelR.prepare (fs, 20.0); mixR.prepare (fs, 20.0); biasR.prepare (fs, 20.0);
    const int mode = params.index (type_);
    driveR.reset (driveGain (mode, (float) params.value (drive) * 0.01f));
    levelR.reset (dbToGain (params.value (level)));
    mixR.reset ((float) params.value (mix) * 0.01f);
    biasR.reset ((float) params.value (bias) * 0.01f);
    toneSm.prepare (fs, 40.0, 32); toneSm.reset ((float) params.value (tone) * 0.01f);
    inMeter.prepare (fs); outMeter.prepare (fs);
    reset();
}

void VulcanProcessor::reset()
{
    if (os) os->reset();
    for (int c = 0; c < 2; ++c)
    {
        for (auto* b : { &preHp[c], &odSplit[c], &midPk[c], &brightSh[c], &toneLp[c], &postLp[c] }) b->reset();
        dcBlock[c].reset(); dryDelay[c].reset();
    }
    gateEnv = 0; gateGain = 1; lastType = -1;
}

void VulcanProcessor::process (juce::AudioBuffer<float>& io, int n, const ProcessContext&)
{
    inMeter.process (io, n);
    float* ch[2] = { io.getWritePointer (0), io.getWritePointer (1) };
    for (int start = 0; start < n; start += maxBlock)
    {
        float* part[2] = { ch[0] + start, ch[1] + start };
        processChunk (part, juce::jmin (maxBlock, n - start));
    }
    outMeter.process (io, n);
}

void VulcanProcessor::processChunk (float* const* ch, int n)
{
    const int mode = params.index (type_);
    if (mode != lastType) { for (int c = 0; c < 2; ++c) { odSplit[c].reset(); postLp[c].reset(); } lastType = mode; }
    driveR.set (driveGain (mode, (float) params.value (drive) * 0.01f));
    // nivel de salida aproximadamente parejo entre circuitos con LEVEL en 0 dB
    static const float trim[] = { 1.0f, 0.5f, 0.35f, 0.4f };
    levelR.set (dbToGain (params.value (level)) * trim[mode]);
    mixR.set ((float) params.value (mix) * 0.01f);
    biasR.set ((float) params.value (bias) * 0.01f);
    const bool useMid = params.on (mid), useBright = params.on (bright), useGate = params.on (gate);
    const float t = toneSm.tick ((float) params.value (tone) * 0.01f);
    for (int c = 0; c < 2; ++c)
    {
        preHp[c].highpass (fs, params.on (tight) ? 180.0 : (mode == fuzz ? 30.0 : 60.0), 0.7071);
        toneLp[c].lowpass (fs, 700.0 * std::pow (18.0, (double) t), 0.7071);   // 700 Hz … 12.6 kHz
        postLp[c].lowpass (fs, mode == boost ? 18000.0 : 6500.0, 0.6);           // filtro de "parlante" del pedal
    }
    const float gAtt = dsp::coefForMs (0.5, fs), gRel = dsp::coefForMs (80.0, fs);
    const float envA = dsp::coefForMs (1.0, fs), envR = dsp::coefForMs (60.0, fs);
    const float gateTh = dbToGain (-58.0f);

    // 1. limpio guardado (para BLEND), compuerta, filtros previos y ganancia
    for (int i = 0; i < n; ++i)
    {
        const float lvl = juce::jmax (std::abs (ch[0][i]), std::abs (ch[1][i]));
        gateEnv = lvl > gateEnv ? envA * gateEnv + (1 - envA) * lvl : envR * gateEnv + (1 - envR) * lvl;
        const float target = ! useGate || gateEnv > gateTh ? 1.0f : 0.05f;
        gateGain = target > gateGain ? gAtt * gateGain + (1 - gAtt) * target : gRel * gateGain + (1 - gRel) * target;
        const float g = driveR.next();
        for (int c = 0; c < 2; ++c)
        {
            const float x = ch[c][i];
            dryBuf.setSample (c, i, dryDelay[c].process (x, latency));
            float y = preHp[c].process (x * gateGain);
            if (useBright) y = brightSh[c].process (y);
            if (mode == od) { const float hi = odSplit[c].process (y); y = y + (g - 1.0f) * hi; }   // la ganancia solo arriba de 720 Hz
            else y *= g;
            ch[c][i] = y;
        }
    }

    // 2. recorte sobremuestreado 4x (BIAS fijo en el bloque)
    const float b = biasR.skip (n);
    {
        juce::dsp::AudioBlock<float> block (const_cast<float**> (ch), 2, (size_t) n);
        auto up = os->processSamplesUp (block);
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            auto* x = up.getChannelPointer (c);
            for (size_t i = 0; i < up.getNumSamples(); ++i) x[i] = shape (mode, x[i], b);
        }
        os->processSamplesDown (block);
    }

    // 3. tono, medios, salida y mezcla
    for (int i = 0; i < n; ++i)
    {
        const float lg = levelR.next(), mx = mixR.next();
        for (int c = 0; c < 2; ++c)
        {
            float y = dcBlock[c].hp (ch[c][i]);
            if (useMid) y = midPk[c].process (y);
            y = toneLp[c].process (postLp[c].process (y)) * lg;
            const float d = dryBuf.getSample (c, i);
            ch[c][i] = dsp::sanitize (d + mx * (y - d));
        }
    }
    for (int c = 0; c < 2; ++c)
        for (auto* bq : { &preHp[c], &odSplit[c], &midPk[c], &brightSh[c], &toneLp[c], &postLp[c] }) bq->sanitizeState();
    gateEnv = dsp::sanitize (gateEnv);
}

void VulcanProcessor::getMeters (MeterFrame& f) { fillLevels (inMeter, outMeter, f); }
} // namespace rs
