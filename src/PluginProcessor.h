#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <vector>

#include "analysis/Analyzer.h"
#include "dsp/Module.h"
#include "dsp/Equalizer.h"
#include "dsp/MultibandDynamics.h"
#include "dsp/Saturator.h"
#include "dsp/Imager.h"
#include "dsp/Maximizer.h"

//==============================================================================
/** rare-steak — intelligent hip-hop mastering.

    Phase 0: a transparent pass-through with the parameter-tree spine in place.
    The AudioProcessorValueTreeState (apvts) is the single source of truth for
    all parameters: it IS the preset, the automation surface, and the UI state.
    Modules and the analysis/Assistant path are layered on in later phases.
*/
class RareSteakAudioProcessor final : public juce::AudioProcessor
{
public:
    RareSteakAudioProcessor();
    ~RareSteakAudioProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==========================================================================
    const juce::String getName() const override { return "rare-steak"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    //==========================================================================
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return apvts; }
    Analyzer& getAnalyzer() noexcept { return analyzer; }
    Maximizer& getMaximizer() noexcept { return maximizer; }

    /** When true, the analyzer is fed the pre-chain INPUT (so the Assistant
        measures the source); otherwise it meters the processed output. */
    void setCaptureInput (bool shouldCapture) noexcept { captureInput.store (shouldCapture); }
    bool isCapturingInput() const noexcept { return captureInput.load(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;

    // The mastering chain: a homogeneous, ordered list of modules in signal
    // order. EQ -> dynamics -> saturation -> imager -> maximizer (always last).
    Equalizer equalizer;
    MultibandDynamics dynamics;
    Saturator saturator;
    Imager imager;
    Maximizer maximizer;
    std::vector<Module*> chain;

    // Delays the dry signal to match the chain latency when the host bypasses us.
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> bypassDelay;

    Analyzer analyzer;
    std::atomic<bool> captureInput { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RareSteakAudioProcessor)
};
