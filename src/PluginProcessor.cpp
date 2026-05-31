#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
RareSteakAudioProcessor::RareSteakAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout
RareSteakAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    // Parameters are added as modules land in later phases. The empty tree is a
    // valid, serialisable state, which keeps preset save/restore working today.
    return layout;
}

//==============================================================================
void RareSteakAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    analyzer.prepare (sampleRate, getTotalNumInputChannels(), samplesPerBlock);
}

void RareSteakAudioProcessor::releaseResources()
{
    analyzer.stop();
}

bool RareSteakAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // A mastering processor: mono or stereo, and the input layout must match the
    // output layout. No special cases beyond that.
    const auto mainOut = layouts.getMainOutputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono()
        && mainOut != juce::AudioChannelSet::stereo())
        return false;

    return mainOut == layouts.getMainInputChannelSet();
}

void RareSteakAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                            juce::MidiBuffer& /*midi*/)
{
    juce::ScopedNoDenormals noDenormals;

    // Transparent pass-through for now. Defensive clear of any output channels
    // that have no corresponding input (e.g. odd host bus configurations).
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    // Feed the metering path. Lock-free; the heavy lifting happens off-thread.
    analyzer.pushAudio (buffer);
}

//==============================================================================
void RareSteakAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void RareSteakAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessorEditor* RareSteakAudioProcessor::createEditor()
{
    return new RareSteakAudioProcessorEditor (*this);
}

//==============================================================================
// This creates new instances of the plugin. Required by the JUCE wrappers.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RareSteakAudioProcessor();
}
