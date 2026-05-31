#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Module.h"
#include "LinkwitzRiley3.h"
#include "Compressor.h"
#include "../params/Parameters.h"

#include <array>

//==============================================================================
/** Three-band dynamics: a Linkwitz-Riley crossover into low/mid/high, each with
    its own stereo-linked compressor, summed back. Defaults are transparent
    (ratio 1:1) so it does nothing until configured; the Assistant sets per-band
    threshold/ratio from the measured per-band crest factor (special care on the
    low band, for 808/sub control). */
class MultibandDynamics final : public Module
{
public:
    explicit MultibandDynamics (juce::AudioProcessorValueTreeState& state);

    void prepare (const juce::dsp::ProcessSpec& spec) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer) override;

    float getGainReductionDb() const noexcept;

private:
    juce::AudioProcessorValueTreeState& apvts;

    std::atomic<float>* bypass  = nullptr;
    std::atomic<float>* xoverLo = nullptr;
    std::atomic<float>* xoverHi = nullptr;

    struct BandParams
    {
        std::atomic<float>* thresh  = nullptr;
        std::atomic<float>* ratio   = nullptr;
        std::atomic<float>* attack  = nullptr;
        std::atomic<float>* release = nullptr;
        std::atomic<float>* makeup  = nullptr;
    };
    std::array<BandParams, 3> bandParams {};

    LinkwitzRiley3 crossover;
    std::array<Compressor, 3> comp;
    juce::AudioBuffer<float> low, mid, high;

    int numChannels = 2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultibandDynamics)
};
