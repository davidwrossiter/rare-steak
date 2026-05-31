#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "analysis/Analyzer.h"

#include <memory>

//==============================================================================
/** Metering UI + a minimal control strip for the maximizer (input gain,
    ceiling, clip drive) and a gain-reduction readout. The full mastering UI
    arrives in the polish phase. */
class RareSteakAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                            private juce::Timer
{
public:
    explicit RareSteakAudioProcessorEditor (RareSteakAudioProcessor&);
    ~RareSteakAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void timerCallback() override;
    void drawSpectrum (juce::Graphics&, juce::Rectangle<float> area);
    void drawMeters   (juce::Graphics&, juce::Rectangle<float> area);
    void setupKnob (juce::Slider&, juce::Label&, const juce::String& name,
                    const char* paramID, std::unique_ptr<SliderAttachment>&);

    static juce::String formatLufs (float v);

    RareSteakAudioProcessor& processorRef;
    AnalysisResults latest;

    juce::Slider inputGainKnob, ceilingKnob, clipDriveKnob;
    juce::Label  inputGainLabel, ceilingLabel, clipDriveLabel;
    std::unique_ptr<SliderAttachment> inputGainAtt, ceilingAtt, clipDriveAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareSteakAudioProcessorEditor)
};
