#include "ScaleFilter.h"
#include <cmath>

void ScaleFilter::prepare (double sampleRate, int numChannels)
{
    fs = sampleRate;

    // sqrt-Hann for analysis and synthesis: their product is a Hann window,
    // which sums to 2.0 at 75 % overlap -> scale by 0.5 for perfect rebuild
    window.resize ((size_t) fftSize);
    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = std::sqrt (0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) fftSize)));

    outputScale = 0.5f;

    frame.assign ((size_t) fftSize * 2, 0.0f);
    gains.assign ((size_t) fftSize / 2 + 1, 1.0f);

    chans.assign ((size_t) juce::jmax (1, numChannels), Channel());
    for (auto& c : chans)
    {
        c.inBuf.assign ((size_t) fftSize, 0.0f);
        c.outAccum.assign ((size_t) fftSize, 0.0f);
    }

    gainsDirty = true;
    reset();
}

void ScaleFilter::reset()
{
    for (auto& c : chans)
    {
        std::fill (c.inBuf.begin(), c.inBuf.end(), 0.0f);
        std::fill (c.outAccum.begin(), c.outAccum.end(), 0.0f);
        c.inPos = c.outPos = c.hopCount = 0;
    }
}

void ScaleFilter::setParameters (bool en, uint16_t noteMask, float toleranceCents, float str)
{
    noteMask &= 0x0FFF;
    if (en != enabled || noteMask != notes
        || std::abs (toleranceCents - tolerance) > 0.01f
        || std::abs (str - strength) > 0.0005f)
    {
        enabled = en;
        notes = noteMask;
        tolerance = toleranceCents;
        strength = str;
        gainsDirty = true;
    }
}

void ScaleFilter::rebuildGains()
{
    gainsDirty = false;
    const int numBins = fftSize / 2 + 1;

    if (! enabled || strength <= 0.0f)
    {
        std::fill (gains.begin(), gains.end(), 1.0f);
        return;
    }

    constexpr float fadeCents  = 30.0f;    // soft edge beyond the tolerance
    constexpr float protectLow = 150.0f;   // below: untouched
    constexpr float protectTop = 300.0f;   // above: fully filtered
    const float floorGain = 1.0f - strength;

    gains[0] = 1.0f;
    for (int k = 1; k < numBins; ++k)
    {
        const float f = (float) k * (float) fs / (float) fftSize;

        float g = floorGain;
        if (notes != 0)
        {
            const float midi = 69.0f + 12.0f * std::log2 (f / 440.0f);
            float best = 1.0e9f;
            for (int pc = 0; pc < 12; ++pc)
            {
                if ((notes >> pc) & 1)
                {
                    float d = std::fmod (midi - (float) pc, 12.0f);
                    if (d < 0.0f)  d += 12.0f;
                    if (d > 6.0f)  d = 12.0f - d;
                    best = juce::jmin (best, d * 100.0f);
                }
            }

            if (best <= tolerance)
                g = 1.0f;
            else if (best < tolerance + fadeCents)
                g = juce::jmap ((best - tolerance) / fadeCents, 1.0f, floorGain);
        }

        // keep the lows intact: a 4096 FFT can't tell low notes apart
        if (f < protectTop)
        {
            const float w = juce::jlimit (0.0f, 1.0f, (f - protectLow) / (protectTop - protectLow));
            g = 1.0f + (g - 1.0f) * w;
        }

        gains[(size_t) k] = g;
    }
}

void ScaleFilter::processFrame (Channel& c)
{
    // oldest sample first
    for (int i = 0; i < fftSize; ++i)
        frame[(size_t) i] = c.inBuf[(size_t) ((c.inPos + i) & (fftSize - 1))] * window[(size_t) i];
    std::fill (frame.begin() + fftSize, frame.end(), 0.0f);

    fft.performRealOnlyForwardTransform (frame.data(), false);

    // frame now holds fftSize complex values (re, im interleaved).
    // Apply the same gain to bin k and its mirror fftSize - k.
    for (int k = 0; k <= fftSize / 2; ++k)
    {
        const float g = gains[(size_t) k];
        frame[(size_t) (2 * k)]     *= g;
        frame[(size_t) (2 * k + 1)] *= g;
        if (k > 0 && k < fftSize / 2)
        {
            const int m = fftSize - k;
            frame[(size_t) (2 * m)]     *= g;
            frame[(size_t) (2 * m + 1)] *= g;
        }
    }

    fft.performRealOnlyInverseTransform (frame.data());

    for (int i = 0; i < fftSize; ++i)
        c.outAccum[(size_t) ((c.outPos + i) & (fftSize - 1))] += frame[(size_t) i] * window[(size_t) i] * outputScale;
}

void ScaleFilter::process (juce::AudioBuffer<float>& buffer)
{
    if (gainsDirty)
        rebuildGains();

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = juce::jmin (buffer.getNumChannels(), (int) chans.size());
    constexpr int mask = fftSize - 1;

    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto& c = chans[(size_t) ch];
        float* data = buffer.getWritePointer (ch);

        for (int n = 0; n < numSamples; ++n)
        {
            c.inBuf[(size_t) c.inPos] = data[n];
            c.inPos = (c.inPos + 1) & mask;

            data[n] = c.outAccum[(size_t) c.outPos];
            c.outAccum[(size_t) c.outPos] = 0.0f;
            c.outPos = (c.outPos + 1) & mask;

            if (++c.hopCount >= hopSize)
            {
                c.hopCount = 0;
                processFrame (c);
            }
        }
    }
}
