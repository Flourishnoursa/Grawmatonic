#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const char* noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    // A minor by default: A B C D E F G
    constexpr bool defaultNotes[12] = { true, false, true, false, true, true, false, true, false, true, false, true };
}

GrawmatonicProcessor::GrawmatonicProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GRAWMATONIC", createLayout())
{
    pWow       = apvts.getRawParameterValue (ParamIDs::wow);
    pDrift     = apvts.getRawParameterValue (ParamIDs::drift);
    pBump      = apvts.getRawParameterValue (ParamIDs::bump);
    pSaturate  = apvts.getRawParameterValue (ParamIDs::saturate);
    pColor     = apvts.getRawParameterValue (ParamIDs::color);
    pMix       = apvts.getRawParameterValue (ParamIDs::mix);
    pRpm       = apvts.getRawParameterValue (ParamIDs::rpm);
    pActive    = apvts.getRawParameterValue (ParamIDs::active);
    pFilterOn  = apvts.getRawParameterValue (ParamIDs::filterOn);
    pTolerance = apvts.getRawParameterValue (ParamIDs::tolerance);
    pStrength  = apvts.getRawParameterValue (ParamIDs::strength);
    for (int i = 0; i < 12; ++i)
        pNotes[(size_t) i] = apvts.getRawParameterValue (ParamIDs::note (i));
}

juce::AudioProcessorValueTreeState::ParameterLayout GrawmatonicProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto percent = [] (const char* id, const char* name, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                                                      NormalisableRange<float> (0.0f, 100.0f, 1.0f), def,
                                                      AudioParameterFloatAttributes().withLabel ("%"));
    };

    layout.add (percent (ParamIDs::wow,      "Wow",      42.0f));
    layout.add (percent (ParamIDs::drift,    "Drift",    28.0f));
    layout.add (percent (ParamIDs::bump,     "Bump",     34.0f));
    layout.add (percent (ParamIDs::saturate, "Saturate", 35.0f));
    layout.add (percent (ParamIDs::color,    "Color",    40.0f));
    layout.add (percent (ParamIDs::mix,      "Mix",      100.0f));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::rpm, 1 }, "RPM",
                                                        StringArray { "33 1/3", "45" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::active, 1 }, "Active", true));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::filterOn, 1 }, "Key Filter", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::tolerance, 1 }, "Tolerance",
                                                       NormalisableRange<float> (5.0f, 60.0f, 1.0f), 30.0f,
                                                       AudioParameterFloatAttributes().withLabel ("c")));
    layout.add (percent (ParamIDs::strength, "Strength", 100.0f));

    for (int i = 0; i < 12; ++i)
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::note (i), 1 },
                                                          String ("Keep ") + noteNames[i], defaultNotes[i]));
    return layout;
}

bool GrawmatonicProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void GrawmatonicProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int channels = juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels());

    wobble.prepare (sampleRate, channels);
    tone.prepare (sampleRate, samplesPerBlock, channels);
    scaleFilter.prepare (sampleRate, channels);

    totalLatency = wobble.getNominalDelaySamples() + ScaleFilter::getLatencySamples();
    setLatencySamples (totalLatency);

    wetBuffer.setSize (channels, samplesPerBlock);
    dryDelay.setSize (channels, juce::nextPowerOfTwo (totalLatency + samplesPerBlock + 1));
    dryDelay.clear();
    dryWritePos = 0;

    mixSmoothed.reset (sampleRate, 0.05);
    mixSmoothed.setCurrentAndTargetValue (*pActive > 0.5f ? pMix->load() * 0.01f : 0.0f);
}

void GrawmatonicProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = juce::jmin (getTotalNumInputChannels(), buffer.getNumChannels());

    for (int ch = numChannels; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (wetBuffer.getNumSamples() < numSamples)
        wetBuffer.setSize (wetBuffer.getNumChannels(), numSamples, false, false, true);

    // --- parameters --------------------------------------------------------
    const float rpm = pRpm->load() > 0.5f ? 45.0f : 33.333f;
    wobble.setParameters (pWow->load() * 0.01f, pDrift->load() * 0.01f, pBump->load() * 0.01f, rpm);
    tone.setParameters (pSaturate->load() * 0.01f, pColor->load() * 0.01f);

    uint16_t mask = 0;
    for (int i = 0; i < 12; ++i)
        if (pNotes[(size_t) i]->load() > 0.5f)
            mask |= (uint16_t) (1u << i);
    scaleFilter.setParameters (pFilterOn->load() > 0.5f, mask, pTolerance->load(), pStrength->load() * 0.01f);

    mixSmoothed.setTargetValue (pActive->load() > 0.5f ? pMix->load() * 0.01f : 0.0f);

    // --- wet path: wobble -> saturation/color -> key filter ----------------
    for (int ch = 0; ch < numChannels; ++ch)
        wetBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    juce::AudioBuffer<float> wet (wetBuffer.getArrayOfWritePointers(), numChannels, numSamples);
    wobble.process (wet);
    tone.process (wet);
    scaleFilter.process (wet);

    // --- dry path, delayed by the same latency, then mix --------------------
    const int dlySize = dryDelay.getNumSamples();
    const int dlyMask = dlySize - 1;

    for (int n = 0; n < numSamples; ++n)
    {
        const float m = mixSmoothed.getNextValue();
        const int writeIdx = (dryWritePos + n) & dlyMask;
        const int readIdx  = (dryWritePos + n - totalLatency + dlySize) & dlyMask;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* d = dryDelay.getWritePointer (ch);
            d[writeIdx] = buffer.getSample (ch, n);
            const float dry = d[readIdx];
            buffer.setSample (ch, n, dry + m * (wet.getSample (ch, n) - dry));
        }
    }
    dryWritePos = (dryWritePos + numSamples) & dlyMask;
}

juce::AudioProcessorEditor* GrawmatonicProcessor::createEditor()
{
    return new GrawmatonicEditor (*this);
}

void GrawmatonicProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void GrawmatonicProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GrawmatonicProcessor();
}
