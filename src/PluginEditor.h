#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

//==============================================================================
/** Phase 0 placeholder editor. Replaced by the real UI in the polish phase. */
class RareSteakAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit RareSteakAudioProcessorEditor (RareSteakAudioProcessor&);
    ~RareSteakAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    RareSteakAudioProcessor& processorRef;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareSteakAudioProcessorEditor)
};
