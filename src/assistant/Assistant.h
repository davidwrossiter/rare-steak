#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "TargetProfile.h"
#include "../analysis/Analyzer.h"

#include <array>

//==============================================================================
/** The settings the Assistant decides on: a full, visible, editable chain. */
struct AssistantSettings
{
    bool  hpfOn = true;
    float hpfFreq = 28.0f;
    float lowShelfGain = 0.0f;
    float highShelfGain = 0.0f;
    std::array<float, 4> bellGain { { 0.0f, 0.0f, 0.0f, 0.0f } };

    std::array<float, 3> bandThreshold { { 0.0f, 0.0f, 0.0f } };
    std::array<float, 3> bandRatio      { { 1.0f, 1.0f, 1.0f } };

    float satDrive = 0.0f;
    float satMix = 100.0f;

    float width = 100.0f;
    float monoFreq = 120.0f;

    float inputGain = 0.0f;
    float ceiling = -1.0f;
};

//==============================================================================
/** The Assistant: a pure mapping from a measurement + a target to a parameter
    set, plus a writer that applies it to the APVTS. Keeping compute() pure makes
    the heuristics unit-testable in isolation. */
namespace assistant
{
    AssistantSettings compute (const AnalysisResults& analysis, const TargetProfile& target);

    /** Writes the settings into the APVTS. Call on the message thread. */
    void apply (const AssistantSettings& settings, juce::AudioProcessorValueTreeState& apvts);
}
