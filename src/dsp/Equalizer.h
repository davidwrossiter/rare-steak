#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Module.h"
#include "Biquad.h"
#include "../params/Parameters.h"

#include <array>

//==============================================================================
/** Mastering EQ: high-pass + low shelf + 4 bells + high shelf, in series.

    Broad, musical shaping (the altitude a master wants) rather than surgical
    cuts. Coefficients are recomputed from the APVTS each block with the
    allocation-free Biquad, so it stays realtime-safe. The Assistant shapes tone
    purely by writing the shelf/bell gains.
*/
class Equalizer final : public Module
{
public:
    explicit Equalizer (juce::AudioProcessorValueTreeState& state);

    void prepare (const juce::dsp::ProcessSpec& spec) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer) override;

private:
    juce::AudioProcessorValueTreeState& apvts;

    std::atomic<float>* bypass  = nullptr;
    std::atomic<float>* hpfFreq = nullptr;
    std::atomic<float>* hpfOn   = nullptr;
    std::atomic<float>* lsFreq  = nullptr;
    std::atomic<float>* lsGain  = nullptr;
    std::atomic<float>* hsFreq  = nullptr;
    std::atomic<float>* hsGain  = nullptr;
    std::array<std::atomic<float>*, params::numEqBells> bellFreq {};
    std::array<std::atomic<float>*, params::numEqBells> bellGain {};
    std::array<std::atomic<float>*, params::numEqBells> bellQ {};

    Biquad hpf, lowShelf, highShelf;
    std::array<Biquad, params::numEqBells> bells;

    double sampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Equalizer)
};
