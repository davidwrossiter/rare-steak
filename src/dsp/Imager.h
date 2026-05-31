#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Module.h"
#include "Biquad.h"
#include "../params/Parameters.h"

//==============================================================================
/** Stereo width via mid/side, with a mono-maker on the low end.

    Width scales the side signal (100% = unchanged, <100% narrower, >100% wider).
    Below the mono frequency the side is removed so the low end stays centred —
    essential for hip-hop translation, club systems and vinyl. Mono input is a
    no-op.
*/
class Imager final : public Module
{
public:
    explicit Imager (juce::AudioProcessorValueTreeState& state) : apvts (state)
    {
        bypass   = apvts.getRawParameterValue (params::imgBypass);
        width    = apvts.getRawParameterValue (params::imgWidth);
        monoFreq = apvts.getRawParameterValue (params::imgMonoFreq);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sampleRate = spec.sampleRate;
        sideHpf.reset();
    }

    void reset() override { sideHpf.reset(); }

    void process (juce::AudioBuffer<float>& buffer) override
    {
        if (bypass->load() > 0.5f || buffer.getNumChannels() < 2)
            return;

        const float w  = juce::jlimit (0.0f, 2.0f, width->load() * 0.01f);
        const float mf = monoFreq->load();
        const bool  makeMono = mf > 25.0f;

        if (makeMono)
            sideHpf.setHighPass (sampleRate, mf, 0.707);

        float* left  = buffer.getWritePointer (0);
        float* right = buffer.getWritePointer (1);
        const int n  = buffer.getNumSamples();

        for (int i = 0; i < n; ++i)
        {
            const float mid  = 0.5f * (left[i] + right[i]);
            float       side = 0.5f * (left[i] - right[i]);

            if (makeMono)
                side = sideHpf.processSample (0, side); // remove low-frequency side

            side *= w;

            left[i]  = mid + side;
            right[i] = mid - side;
        }
    }

private:
    juce::AudioProcessorValueTreeState& apvts;
    std::atomic<float>* bypass   = nullptr;
    std::atomic<float>* width    = nullptr;
    std::atomic<float>* monoFreq = nullptr;

    Biquad sideHpf;
    double sampleRate = 44100.0;
};
