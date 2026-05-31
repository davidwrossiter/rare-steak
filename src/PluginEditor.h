#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "analysis/Analyzer.h"

#include <memory>

//==============================================================================
/** Metering + the Assistant: a MASTER button that listens to the source for a
    few seconds, then configures the whole chain toward the selected hip-hop
    target. Plus a minimal maximizer control strip. The full UI is Phase 7. */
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

    struct Layout
    {
        juce::Rectangle<int> header, status, spectrum, meters, controls;
    };
    Layout computeLayout() const;

    void timerCallback() override;
    void startCapture();
    void finishCapture();
    void drawSpectrum (juce::Graphics&, juce::Rectangle<float> area);
    void drawMeters   (juce::Graphics&, juce::Rectangle<float> area);
    void setupKnob (juce::Slider&, juce::Label&, const juce::String& name,
                    const char* paramID, std::unique_ptr<SliderAttachment>&);

    static juce::String formatLufs (float v);

    RareSteakAudioProcessor& processorRef;
    AnalysisResults latest;

    juce::TextButton masterButton { "MASTER" };
    juce::ComboBox   targetBox;
    juce::Label      statusLabel;

    bool capturing = false;
    int  captureFramesRemaining = 0;
    static constexpr double captureSeconds = 6.0;
    static constexpr int timerHz = 30;

    juce::Slider inputGainKnob, ceilingKnob, clipDriveKnob;
    juce::Label  inputGainLabel, ceilingLabel, clipDriveLabel;
    std::unique_ptr<SliderAttachment> inputGainAtt, ceilingAtt, clipDriveAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareSteakAudioProcessorEditor)
};
