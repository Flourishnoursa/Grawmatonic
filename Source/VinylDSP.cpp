#include "VinylDSP.h"
#include <cmath>

namespace
{
    constexpr double twoPi = 6.283185307179586;

    // Depths at 100 % (in cents)
    constexpr float wowMaxCents     = 30.0f;
    constexpr float walkMaxCents    = 12.0f;
    constexpr float bumpMaxCents    = 28.0f;
    constexpr float flutterMaxCents = 3.5f;

    constexpr double wowBaseHz      = 0.32;
    constexpr double flutterHz      = 9.0;

    // mean of max(0, sin)^6 over one cycle = 0.5 * 5/16; subtract it so the
    // bump is centred on zero and the pitch stays in key on average
    constexpr float bumpMean = 0.15625f;
}

// ============================================================================
void VinylWobble::prepare (double sampleRate, int numChannels)
{
    fs = sampleRate;
    baseDelay = 0.040 * fs;
    minDelay  = 0.004 * fs;
    maxDelay  = 0.100 * fs;

    bufferSize = juce::nextPowerOfTwo ((int) std::ceil (0.150 * fs) + 8);
    delayBuffers.assign ((size_t) juce::jmax (1, numChannels), std::vector<float> ((size_t) bufferSize, 0.0f));

    for (auto* s : { &wowAmt, &driftAmt, &bumpAmt })
        s->reset (sampleRate, 0.05);

    reset();
}

void VinylWobble::reset()
{
    for (auto& b : delayBuffers)
        std::fill (b.begin(), b.end(), 0.0f);

    writePos = 0;
    currentDelay = baseDelay;
    wowPhase = bumpPhase = flutterPhase = 0.0;
    driftNoise = driftNoiseTarget = 0.0f;
    wanderRate = wanderDepth = wanderRateTarget = wanderDepthTarget = 0.0f;
    noiseCounter = 0;
}

void VinylWobble::setParameters (float wow, float drift, float bump, float newRpm)
{
    wowAmt.setTargetValue (wow);
    driftAmt.setTargetValue (drift);
    bumpAmt.setTargetValue (bump);
    rpm = newRpm;
}

float VinylWobble::nextPitchCents (float& bumpOut)
{
    const float wow   = wowAmt.getNextValue();
    const float drift = driftAmt.getNextValue();
    const float bump  = bumpAmt.getNextValue();

    // --- slow random targets, picked about every 0.7 s ---------------------
    if (--noiseCounter <= 0)
    {
        noiseCounter = (int) (0.7 * fs);
        driftNoiseTarget  = random.nextFloat() * 2.0f - 1.0f;
        wanderRateTarget  = (random.nextFloat() * 2.0f - 1.0f) * 0.6f;
        wanderDepthTarget = random.nextFloat() * 2.0f - 1.0f;
    }

    const float smooth = (float) (1.0 - std::exp (-twoPi * 0.25 / fs));
    driftNoise  += (driftNoiseTarget  - driftNoise)  * smooth;
    wanderRate  += (wanderRateTarget  - wanderRate)  * smooth;
    wanderDepth += (wanderDepthTarget - wanderDepth) * smooth;

    // --- WOW: slow sine whose speed and depth wander with DRIFT -------------
    const double wowHz = wowBaseHz * (1.0 + drift * wanderRate);
    wowPhase += wowHz / fs;
    if (wowPhase >= 1.0) wowPhase -= 1.0;

    const float wowDepth = wowMaxCents * wow * (1.0f + 0.5f * drift * wanderDepth);
    const float wowCents = wowDepth * (float) std::sin (twoPi * wowPhase);

    // --- DRIFT: slow random pitch walk -------------------------------------
    const float walkCents = walkMaxCents * drift * driftNoise;

    // --- BUMP: one bump per record rotation + a little flutter -------------
    bumpPhase += (rpm / 60.0) / fs;
    if (bumpPhase >= 1.0) bumpPhase -= 1.0;

    const float s = (float) std::sin (twoPi * bumpPhase);
    const float pulse = (s > 0.0f ? s * s * s * s * s * s : 0.0f) - bumpMean;

    flutterPhase += flutterHz / fs;
    if (flutterPhase >= 1.0) flutterPhase -= 1.0;

    const float bumpCents = bumpMaxCents * bump * pulse
                          + flutterMaxCents * bump * (float) std::sin (twoPi * flutterPhase);

    bumpOut = bumpCents;
    return wowCents + walkCents + bumpCents;
}

float VinylWobble::readInterpolated (const std::vector<float>& buf, double readPos) const
{
    // 4-point cubic Hermite interpolation
    const int mask = bufferSize - 1;
    const int i1 = (int) std::floor (readPos);
    const float t = (float) (readPos - i1);

    const float y0 = buf[(size_t) ((i1 - 1) & mask)];
    const float y1 = buf[(size_t) ( i1      & mask)];
    const float y2 = buf[(size_t) ((i1 + 1) & mask)];
    const float y3 = buf[(size_t) ((i1 + 2) & mask)];

    const float c0 = y1;
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * t + c2) * t + c1) * t + c0;
}

void VinylWobble::process (juce::AudioBuffer<float>& buffer)
{
    const int numSamples  = buffer.getNumSamples();
    const int numChannels = juce::jmin (buffer.getNumChannels(), (int) delayBuffers.size());
    const int mask = bufferSize - 1;

    // pull the delay back toward its centre over a few seconds, so it never
    // runs into its limits (this keeps the pitch centred too)
    const double leak = 1.0 / (2.5 * fs);

    float total = 0.0f, bumpC = 0.0f;

    for (int n = 0; n < numSamples; ++n)
    {
        total = nextPitchCents (bumpC);
        const double ratio = std::exp2 (total / 1200.0);

        // reading faster than real time (ratio > 1) shortens the delay
        currentDelay += (1.0 - ratio);
        currentDelay += (baseDelay - currentDelay) * leak;
        currentDelay = juce::jlimit (minDelay, maxDelay, currentDelay);

        double readPos = (double) writePos - currentDelay;
        if (readPos < 0.0) readPos += bufferSize;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& buf = delayBuffers[(size_t) ch];
            float* data = buffer.getWritePointer (ch);
            buf[(size_t) writePos] = data[n];
            data[n] = readInterpolated (buf, readPos);
        }

        writePos = (writePos + 1) & mask;
    }

    currentTotalCents.store (total);
    currentBumpCents.store (bumpC);
}

// ============================================================================
void ToneStage::prepare (double sampleRate, int, int numChannels)
{
    fs = sampleRate;
    channels = juce::jmax (1, numChannels);
    // IIR filters can't be copied, so rebuild the vectors in place
    for (auto* v : { &highPass, &lowPass, &midPeak })
    {
        v->clear();
        v->resize ((size_t) channels);
    }
    dcX1.assign ((size_t) channels, 0.0f);
    dcY1.assign ((size_t) channels, 0.0f);
    satAmt.reset (sampleRate, 0.05);
    colorValue = -1.0f;
    setParameters (0.0f, 0.0f);
    reset();
}

void ToneStage::reset()
{
    for (auto* v : { &highPass, &lowPass, &midPeak })
        for (auto& f : *v)
            f.reset();
    std::fill (dcX1.begin(), dcX1.end(), 0.0f);
    std::fill (dcY1.begin(), dcY1.end(), 0.0f);
}

void ToneStage::setParameters (float saturate, float color)
{
    satAmt.setTargetValue (saturate);

    if (std::abs (color - colorValue) > 0.002f)
    {
        colorValue = color;
        updateFilters();
    }
}

void ToneStage::updateFilters()
{
    const float c = colorValue;
    const float hpHz = 20.0f * std::pow (9.0f, c);                         // 20 Hz -> 180 Hz
    const float lpHz = juce::jmin (20000.0f * std::pow (0.225f, c),        // 20 kHz -> 4.5 kHz
                                   (float) (fs * 0.45));
    const float midDb = 4.0f * c;                                          // 0 -> +4 dB at 1.2 kHz

    auto hp = juce::dsp::IIR::Coefficients<float>::makeHighPass (fs, hpHz, 0.707f);
    auto lp = juce::dsp::IIR::Coefficients<float>::makeLowPass  (fs, lpHz, 0.707f);
    auto pk = juce::dsp::IIR::Coefficients<float>::makePeakFilter (fs, 1200.0f, 0.7f,
                                                                   juce::Decibels::decibelsToGain (midDb));
    for (int ch = 0; ch < channels; ++ch)
    {
        highPass[(size_t) ch].coefficients = hp;
        lowPass [(size_t) ch].coefficients = lp;
        midPeak [(size_t) ch].coefficients = pk;
    }
}

void ToneStage::process (juce::AudioBuffer<float>& buffer)
{
    const int numSamples  = buffer.getNumSamples();
    const int numChannels = juce::jmin (buffer.getNumChannels(), channels);

    // the saturation amount is shared by all channels, so compute it once
    std::vector<float> satPerSample ((size_t) numSamples);
    for (int n = 0; n < numSamples; ++n)
        satPerSample[(size_t) n] = satAmt.getNextValue();

    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* data = buffer.getWritePointer (ch);
        auto& hp = highPass[(size_t) ch];
        auto& lp = lowPass [(size_t) ch];
        auto& pk = midPeak [(size_t) ch];
        float& x1 = dcX1[(size_t) ch];
        float& y1 = dcY1[(size_t) ch];

        for (int n = 0; n < numSamples; ++n)
        {
            float x = data[n];
            const float s = satPerSample[(size_t) n];

            if (s > 0.0005f)
            {
                // a touch of even-order asymmetry for warmth, then soft clip
                const float drive = 1.0f + 8.0f * s;
                const float xa = x + 0.12f * s * x * x;
                const float sat = std::tanh (drive * xa) / drive * (1.0f + 1.5f * s);
                const float blend = juce::jmin (1.0f, s * 4.0f);
                x += blend * (sat - x);
            }

            // DC blocker (removes the offset the asymmetry creates)
            const float y = x - x1 + 0.9995f * y1;
            x1 = x;
            y1 = y;

            float out = hp.processSample (y);
            out = pk.processSample (out);
            out = lp.processSample (out);
            data[n] = out;
        }
    }
}
