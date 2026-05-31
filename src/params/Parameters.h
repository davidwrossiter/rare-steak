#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

//==============================================================================
/** Central registry of parameter IDs and the layout builders that add them to
    the APVTS. Keeping the IDs here (one source of truth) means modules, the UI,
    and the Assistant all refer to the same strings. */
namespace params
{
    // --- Maximizer ----------------------------------------------------------
    inline constexpr const char* maxInputGain = "max_input_gain";
    inline constexpr const char* maxCeiling   = "max_ceiling";
    inline constexpr const char* maxRelease   = "max_release";
    inline constexpr const char* maxClipDrive = "max_clip_drive";

    inline void addMaximizer (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
    {
        using Float = juce::AudioParameterFloat;
        using Range = juce::NormalisableRange<float>;

        layout.add (std::make_unique<Float> (
            juce::ParameterID { maxInputGain, 1 }, "Input Gain",
            Range { -12.0f, 24.0f, 0.01f }, 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));

        layout.add (std::make_unique<Float> (
            juce::ParameterID { maxCeiling, 1 }, "Ceiling",
            Range { -6.0f, 0.0f, 0.01f }, -1.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dBTP")));

        layout.add (std::make_unique<Float> (
            juce::ParameterID { maxRelease, 1 }, "Release",
            Range { 1.0f, 1000.0f, 0.1f, 0.4f }, 100.0f,
            juce::AudioParameterFloatAttributes().withLabel ("ms")));

        layout.add (std::make_unique<Float> (
            juce::ParameterID { maxClipDrive, 1 }, "Clip Drive",
            Range { 0.0f, 12.0f, 0.01f }, 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));
    }

    //=========================================================================
    inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        addMaximizer (layout);
        return layout;
    }
}
