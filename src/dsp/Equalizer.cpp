#include "Equalizer.h"

Equalizer::Equalizer (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    bypass  = apvts.getRawParameterValue (params::eqBypass);
    hpfFreq = apvts.getRawParameterValue (params::eqHpfFreq);
    hpfOn   = apvts.getRawParameterValue (params::eqHpfOn);
    lsFreq  = apvts.getRawParameterValue (params::eqLsFreq);
    lsGain  = apvts.getRawParameterValue (params::eqLsGain);
    hsFreq  = apvts.getRawParameterValue (params::eqHsFreq);
    hsGain  = apvts.getRawParameterValue (params::eqHsGain);

    for (int i = 0; i < params::numEqBells; ++i)
    {
        bellFreq[(size_t) i] = apvts.getRawParameterValue (params::eqBellFreq[(size_t) i]);
        bellGain[(size_t) i] = apvts.getRawParameterValue (params::eqBellGain[(size_t) i]);
        bellQ[(size_t) i]    = apvts.getRawParameterValue (params::eqBellQ[(size_t) i]);
    }
}

void Equalizer::prepare (const juce::dsp::ProcessSpec& spec)
{
    sampleRate = spec.sampleRate;
    reset();
}

void Equalizer::reset()
{
    hpf.reset();
    lowShelf.reset();
    highShelf.reset();
    for (auto& b : bells)
        b.reset();
}

void Equalizer::process (juce::AudioBuffer<float>& buffer)
{
    if (bypass->load() > 0.5f)
        return;

    const int nCh = juce::jmin (buffer.getNumChannels(), Biquad::maxChannels);

    if (hpfOn->load() > 0.5f)
    {
        hpf.setHighPass (sampleRate, hpfFreq->load(), 0.707);
        hpf.processBlock (buffer, nCh);
    }

    lowShelf.setLowShelf (sampleRate, lsFreq->load(), 0.707, lsGain->load());
    lowShelf.processBlock (buffer, nCh);

    for (int i = 0; i < params::numEqBells; ++i)
    {
        bells[(size_t) i].setPeak (sampleRate,
                                   bellFreq[(size_t) i]->load(),
                                   bellQ[(size_t) i]->load(),
                                   bellGain[(size_t) i]->load());
        bells[(size_t) i].processBlock (buffer, nCh);
    }

    highShelf.setHighShelf (sampleRate, hsFreq->load(), 0.707, hsGain->load());
    highShelf.processBlock (buffer, nCh);
}
