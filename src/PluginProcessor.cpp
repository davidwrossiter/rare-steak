#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "params/Parameters.h"

//==============================================================================
RareSteakAudioProcessor::RareSteakAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout()),
      equalizer (apvts),
      dynamics (apvts),
      saturator (apvts),
      imager (apvts),
      maximizer (apvts)
{
    // Build the chain in signal order. The maximizer is always last.
    chain = { &equalizer, &dynamics, &saturator, &imager, &maximizer };
}

juce::AudioProcessorValueTreeState::ParameterLayout
RareSteakAudioProcessor::createParameterLayout()
{
    return params::createLayout();
}

//==============================================================================
void RareSteakAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int numChannels = juce::jmax (1, getTotalNumOutputChannels());

    const juce::dsp::ProcessSpec spec {
        sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels
    };

    int latency = 0;
    for (auto* m : chain)
    {
        m->prepare (spec);
        latency += m->getLatencySamples();
    }
    setLatencySamples (latency);

    // Latency-matched bypass: delay the dry signal by the same amount so a host
    // bypass doesn't shift our audio in time.
    bypassDelay.prepare (spec);
    bypassDelay.setMaximumDelayInSamples (juce::jmax (1, latency));
    bypassDelay.setDelay ((float) latency);
    bypassDelay.reset();

    analyzer.prepare (sampleRate, numChannels, samplesPerBlock);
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

    // Defensive clear of any output channels that have no corresponding input
    // (e.g. odd host bus configurations).
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    const bool capturing = captureInput.load();

    // During an Assistant capture, measure the pre-chain INPUT (the source).
    if (capturing)
        analyzer.pushAudio (buffer);

    // Run the mastering chain in order.
    for (auto* m : chain)
        m->process (buffer);

    // Otherwise meter the processed OUTPUT (what you deliver). Lock-free; the
    // heavy lifting happens off-thread.
    if (! capturing)
        analyzer.pushAudio (buffer);
}

void RareSteakAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer,
                                                    juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (getLatencySamples() <= 0)
        return;

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);
    bypassDelay.process (context);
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
