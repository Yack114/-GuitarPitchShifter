#include "PluginProcessor.h"

GuitarPitchShifterProcessor::GuitarPitchShifterProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    semis    = apvts.getRawParameterValue ("semitones");
    cents    = apvts.getRawParameterValue ("cents");
    windowMs = apvts.getRawParameterValue ("window");
    mix      = apvts.getRawParameterValue ("mix");
}

juce::AudioProcessorValueTreeState::ParameterLayout GuitarPitchShifterProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterInt>   (ParameterID { "semitones", 1 }, "Semitones", -12, 12, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "cents", 1 }, "Fine (cents)",
                                                  NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "window", 1 }, "Target Window (ms)",
                                                  NormalisableRange<float> (4.0f, 40.0f, 0.1f), 10.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix (%)",
                                                  NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f));
    return l;
}

bool GuitarPitchShifterProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && out == l.getMainInputChannelSet();
}

void GuitarPitchShifterProcessor::prepareToPlay (double sampleRate, int)
{
    const float target = windowMs->load() * 0.001f * (float) sampleRate;
    for (auto& e : engines) e.prepare (sampleRate, target);

    ratioSmooth.reset (sampleRate, 0.02);
    ratioSmooth.setCurrentAndTargetValue (std::pow (2.0f, (semis->load() + cents->load() * 0.01f) / 12.0f));

    // Reported (average) latency: half the sweep window. Low notes need a longer window.
    setLatencySamples ((int) (target * 0.5f) + 2);
}

void GuitarPitchShifterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numCh      = juce::jmin (buffer.getNumChannels(), 2);
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, numSamples);

    ratioSmooth.setTargetValue (std::pow (2.0f, (semis->load() + cents->load() * 0.01f) / 12.0f));
    const float target = windowMs->load() * 0.001f * (float) getSampleRate();
    const float wet = mix->load() * 0.01f, dry = 1.0f - wet;

    for (int i = 0; i < numSamples; ++i)
    {
        const float ratio = ratioSmooth.getNextValue();
        for (int c = 0; c < numCh; ++c)
        {
            float* d = buffer.getWritePointer (c);
            const float in = d[i];
            d[i] = in * dry + engines[c].process (in, ratio, target) * wet;
        }
    }
}

juce::AudioProcessorEditor* GuitarPitchShifterProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
}

void GuitarPitchShifterProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void GuitarPitchShifterProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GuitarPitchShifterProcessor();
}
