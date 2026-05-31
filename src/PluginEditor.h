#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "analysis/Analyzer.h"

//==============================================================================
/** Phase 1 metering UI: a normalised long-term-average spectrum (the tonal
    balance) plus LUFS (momentary / short-term / integrated) and true-peak
    readouts. The real mastering UI arrives in the polish phase. */
class RareSteakAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                            private juce::Timer
{
public:
    explicit RareSteakAudioProcessorEditor (RareSteakAudioProcessor&);
    ~RareSteakAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawSpectrum (juce::Graphics&, juce::Rectangle<float> area);
    void drawMeters   (juce::Graphics&, juce::Rectangle<float> area);

    static juce::String formatLufs (float v);

    RareSteakAudioProcessor& processorRef;
    AnalysisResults latest;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareSteakAudioProcessorEditor)
};
