#include "PluginEditor.h"

//==============================================================================
RareSteakAudioProcessorEditor::RareSteakAudioProcessorEditor (RareSteakAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setSize (640, 360);
}

void RareSteakAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff14110f));

    auto bounds = getLocalBounds().reduced (24);

    g.setColour (juce::Colour (0xffd14b28));
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText ("rare-steak", bounds.removeFromTop (44), juce::Justification::topLeft);

    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.setFont (juce::FontOptions (14.0f));
    g.drawText ("intelligent hip-hop mastering",
                bounds.removeFromTop (22), juce::Justification::topLeft);

    g.setColour (juce::Colours::white.withAlpha (0.30f));
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("Phase 0 - skeleton (transparent pass-through)",
                getLocalBounds().reduced (24).removeFromBottom (24),
                juce::Justification::bottomLeft);
}

void RareSteakAudioProcessorEditor::resized() {}
