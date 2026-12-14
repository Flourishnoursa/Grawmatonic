#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <vector>

// ============================================================================
// VinylWobble
// Pitch modulation like a record on an imperfect turntable:
//   * WOW    - slow, smooth pitch drift
//   * DRIFT  - randomness: the wow wanders in speed and depth, plus a slow
//              random pitch walk
//   * BUMP   - one short pitch bump per rotation of the record (warped disc),
//              plus a little fast flutter
// The pitch curve is always centred on the original pitch, so on average the
// audio stays in its key. It is applied by reading a short delay line at a
// varying speed (no repitching algorithm, no artefacts).
// ============================================================================
class VinylWobble
{
public:
    void prepare (double sampleRate, int numChannels);
    void reset();

    // amounts 0..1, rpm 33.333 or 45
    void setParameters (float wow, float drift, float bump, float rpm);

    void process (juce::AudioBuffer<float>& buffer);

    // Average delay this stage adds, in samples (reported as latency).
    int getNominalDelaySamples() const noexcept { return (int) baseDelay; }

    // Current delay and its limits, in samples (for testing / metering).
    double getCurrentDelaySamples() const noexcept { return currentDelay; }
    double getMinDelaySamples() const noexcept { return minDelay; }
    double getMaxDelaySamples() const noexcept { return maxDelay; }

    // For the display (cents). Safe to read from the UI thread.
    std::atomic<float> currentTotalCents { 0.0f };
    std::atomic<float> currentBumpCents  { 0.0f };

private:
    float nextPitchCents (float& bumpOut);
    float readInterpolated (const std::vector<float>& buf, double readPos) const;

    double fs = 44100.0;
    int bufferSize = 0;
    int writePos = 0;
    std::vector<std::vector<float>> delayBuffers;

    double baseDelay = 0.0;     // samples
    double currentDelay = 0.0;  // samples
    double minDelay = 0.0, maxDelay = 0.0;

    // modulation state
    double wowPhase = 0.0, bumpPhase = 0.0, flutterPhase = 0.0;
    float  driftNoise = 0.0f, driftNoiseTarget = 0.0f;
    float  wanderRate = 0.0f, wanderDepth = 0.0f;
    float  wanderRateTarget = 0.0f, wanderDepthTarget = 0.0f;
    int    noiseCounter = 0;
    juce::Random random { 0x6772 };

    juce::SmoothedValue<float> wowAmt, driftAmt, bumpAmt;
    float rpm = 33.333f;
};

// ============================================================================
// ToneStage: SATURATE (warm soft clipping) and COLOR (aged vinyl tone:
// thinner lows, softer highs, a little mid push).
// ============================================================================
class ToneStage
{
public:
    void prepare (double sampleRate, int maxBlock, int numChannels);
    void reset();
    void setParameters (float saturate, float color);
    void process (juce::AudioBuffer<float>& buffer);

private:
    void updateFilters();

    double fs = 44100.0;
    int channels = 2;
    float colorValue = -1.0f;
    juce::SmoothedValue<float> satAmt;

    using IIR = juce::dsp::IIR::Filter<float>;
    std::vector<IIR> highPass, lowPass, midPeak;
    std::vector<float> dcX1, dcY1;
};
