#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Module.h"
#include "../params/Parameters.h"

#include <cmath>

//==============================================================================
/** Broadband tanh saturation — the harmonic "character" the reference sound
    (Alchemist warmth, Mike Dean thickness) lives on. Drive sets how hard the
    waveshaper is pushed (0 dB = bypass); mix blends dry/wet for parallel warmth.

    The shaper is normalised (tanh(g·x)/g) so it's unity for small signals and
    can never exceed full scale. v1 runs at base rate; oversampling to tame the
    last bit of aliasing is a polish-phase refinement.
*/
class Saturator final : public Module
{
public:
    explicit Saturator (juce::AudioProcessorValueTreeState& state) : apvts (state)
    {
        bypass = apvts.getRawParameterValue (params::satBypass);
        drive  = apvts.getRawParameterValue (params::satDrive);
        mix    = apvts.getRawParameterValue (params::satMix);
    }

    void prepare (const juce::dsp::ProcessSpec&) override {}
    void reset() override {}

    void process (juce::AudioBuffer<float>& buffer) override
    {
        if (bypass->load() > 0.5f)
            return;

        const float driveDb = drive->load();
        if (driveDb < 0.01f)
            return; // bypass — exactly transparent

        const float g   = juce::Decibels::decibelsToGain (driveDb);
        const float inv = 1.0f / g;
        const float wet = juce::jlimit (0.0f, 1.0f, mix->load() * 0.01f);
        const float dry = 1.0f - wet;

        const int n  = buffer.getNumSamples();
        const int ch = buffer.getNumChannels();

        for (int c = 0; c < ch; ++c)
        {
            float* p = buffer.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                const float x = p[i];
                const float shaped = std::tanh (g * x) * inv;
                p[i] = dry * x + wet * shaped;
            }
        }
    }

private:
    juce::AudioProcessorValueTreeState& apvts;
    std::atomic<float>* bypass = nullptr;
    std::atomic<float>* drive  = nullptr;
    std::atomic<float>* mix    = nullptr;
};
