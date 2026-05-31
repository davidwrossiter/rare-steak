#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Module.h"
#include "Limiter.h"
#include "SoftClipper.h"

//==============================================================================
/** The loudness stage and final module in the chain:

        input gain -> soft clip -> true-peak limiter (ceiling)

    The soft clip rounds peaks ahead of the limiter (adds character, lets the
    limiter work less). Parameters are read from the shared APVTS each block.
*/
class Maximizer final : public Module
{
public:
    explicit Maximizer (juce::AudioProcessorValueTreeState& state);

    void prepare (const juce::dsp::ProcessSpec& spec) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer) override;
    int getLatencySamples() const override { return limiter.getLatencySamples(); }

    float getGainReductionDb() const noexcept { return limiter.getGainReductionDb(); }

private:
    juce::AudioProcessorValueTreeState& apvts;

    std::atomic<float>* inputGainDb = nullptr;
    std::atomic<float>* ceilingDb   = nullptr;
    std::atomic<float>* releaseMs    = nullptr;
    std::atomic<float>* clipDriveDb = nullptr;

    juce::SmoothedValue<float> inputGain;
    SoftClipper clipper;
    Limiter limiter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Maximizer)
};
