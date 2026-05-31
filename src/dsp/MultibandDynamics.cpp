#include "MultibandDynamics.h"

MultibandDynamics::MultibandDynamics (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    bypass  = apvts.getRawParameterValue (params::dynBypass);
    xoverLo = apvts.getRawParameterValue (params::dynXoverLo);
    xoverHi = apvts.getRawParameterValue (params::dynXoverHi);

    for (int b = 0; b < 3; ++b)
        bandParams[(size_t) b] = {
            apvts.getRawParameterValue (params::dynThresh[(size_t) b]),
            apvts.getRawParameterValue (params::dynRatio[(size_t) b]),
            apvts.getRawParameterValue (params::dynAttack[(size_t) b]),
            apvts.getRawParameterValue (params::dynRelease[(size_t) b]),
            apvts.getRawParameterValue (params::dynMakeup[(size_t) b])
        };
}

void MultibandDynamics::prepare (const juce::dsp::ProcessSpec& spec)
{
    numChannels = juce::jmin ((int) spec.numChannels, 2);
    crossover.prepare (spec);

    for (auto& c : comp)
        c.prepare (spec.sampleRate);

    const int mb = (int) spec.maximumBlockSize;
    low.setSize (numChannels, mb);
    mid.setSize (numChannels, mb);
    high.setSize (numChannels, mb);

    reset();
}

void MultibandDynamics::reset()
{
    crossover.reset();
    for (auto& c : comp) c.reset();
    low.clear(); mid.clear(); high.clear();
}

void MultibandDynamics::process (juce::AudioBuffer<float>& buffer)
{
    if (bypass->load() > 0.5f)
        return;

    const int n  = buffer.getNumSamples();
    const int ch = juce::jmin (buffer.getNumChannels(), numChannels);

    crossover.setCrossovers (xoverLo->load(), xoverHi->load());
    crossover.split (buffer, low, mid, high, n, ch);

    juce::AudioBuffer<float>* bandBuffers[3] = { &low, &mid, &high };
    for (int b = 0; b < 3; ++b)
    {
        const auto& bp = bandParams[(size_t) b];
        comp[(size_t) b].setParameters (bp.thresh->load(), bp.ratio->load(),
                                        bp.attack->load(), bp.release->load(),
                                        bp.makeup->load());

        juce::AudioBuffer<float> view (bandBuffers[b]->getArrayOfWritePointers(), ch, n);
        comp[(size_t) b].process (view);
    }

    // Recombine.
    for (int c = 0; c < ch; ++c)
    {
        buffer.copyFrom (c, 0, low,  c, 0, n);
        buffer.addFrom  (c, 0, mid,  c, 0, n);
        buffer.addFrom  (c, 0, high, c, 0, n);
    }
}

float MultibandDynamics::getGainReductionDb() const noexcept
{
    float gr = 0.0f;
    for (const auto& c : comp)
        gr = juce::jmin (gr, c.getGainReductionDb());
    return gr;
}
