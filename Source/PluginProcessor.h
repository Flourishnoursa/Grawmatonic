#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "VinylDSP.h"
#include "ScaleFilter.h"

namespace ParamIDs
{
    inline constexpr const char* wow       = "wow";
    inline constexpr const char* drift     = "drift";
    inline constexpr const char* bump      = "bump";
    inline constexpr const char* saturate  = "saturate";
    inline constexpr const char* color     = "color";
    inline constexpr const char* mix       = "mix";
    inline constexpr const char* rpm       = "rpm";
    inline constexpr const char* active    = "active";
    inline constexpr const char* filterOn  = "filterOn";
    inline constexpr const char* tolerance = "tolerance";
    inline constexpr const char* strength  = "strength";

    inline juce::String note (int i) { return "note" + juce::String (i); }
}

class GrawmatonicProcessor : public juce::AudioProcessor
{
public:
    GrawmatonicProcessor();
    ~GrawmatonicProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Grawmatonic"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.2; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "VINYL_01"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;

    // read by the editor for the live display
    float getCurrentCents() const noexcept     { return wobble.currentTotalCents.load(); }
    float getCurrentBumpCents() const noexcept { return wobble.currentBumpCents.load(); }

private:
    VinylWobble wobble;
    ToneStage   tone;
    ScaleFilter scaleFilter;

    juce::AudioBuffer<float> wetBuffer;
    juce::AudioBuffer<float> dryDelay;   // keeps the dry signal lined up with the wet
    int dryWritePos = 0;
    int totalLatency = 0;

    juce::SmoothedValue<float> mixSmoothed;

    // cached parameter pointers
    std::atomic<float>* pWow = nullptr;
    std::atomic<float>* pDrift = nullptr;
    std::atomic<float>* pBump = nullptr;
    std::atomic<float>* pSaturate = nullptr;
    std::atomic<float>* pColor = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pRpm = nullptr;
    std::atomic<float>* pActive = nullptr;
    std::atomic<float>* pFilterOn = nullptr;
    std::atomic<float>* pTolerance = nullptr;
    std::atomic<float>* pStrength = nullptr;
    std::array<std::atomic<float>*, 12> pNotes {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrawmatonicProcessor)
};
