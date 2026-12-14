#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <cstdint>

// ============================================================================
// ScaleFilter
// Splits the sound into narrow frequency bands (STFT, 4096-point FFT) and
// turns down every band whose pitch is not close to one of the kept notes.
// Nothing is repitched: notes outside the chosen key are simply removed.
//
//   * notes      - 12-bit mask, bit 0 = C ... bit 11 = B
//   * tolerance  - how far (in cents) a band may sit from a kept note and
//                  still pass untouched. Lets the vinyl wobble through.
//   * strength   - 0 = nothing removed, 1 = out-of-key bands fully muted
//
// Low frequencies can't be separated into single notes with a short FFT, so
// everything below ~150 Hz passes untouched (fading in up to ~300 Hz).
// The latency is constant (4096 samples) whether the filter is on or off.
// ============================================================================
class ScaleFilter
{
public:
    static constexpr int fftOrder = 12;
    static constexpr int fftSize  = 1 << fftOrder;   // 4096
    static constexpr int hopSize  = fftSize / 4;

    void prepare (double sampleRate, int numChannels);
    void reset();
    void setParameters (bool enabled, uint16_t noteMask, float toleranceCents, float strength);
    void process (juce::AudioBuffer<float>& buffer);

    static constexpr int getLatencySamples() noexcept { return fftSize; }

private:
    struct Channel
    {
        std::vector<float> inBuf, outAccum;
        int inPos = 0, outPos = 0, hopCount = 0;
    };

    void processFrame (Channel& c);
    void rebuildGains();

    double fs = 44100.0;
    juce::dsp::FFT fft { fftOrder };
    std::vector<float> window, frame, gains;
    std::vector<Channel> chans;
    float outputScale = 1.0f;

    bool  enabled = false;
    uint16_t notes = 0;
    float tolerance = 30.0f, strength = 1.0f;
    bool  gainsDirty = true;
};
