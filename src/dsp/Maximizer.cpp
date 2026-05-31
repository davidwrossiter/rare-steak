#include "Maximizer.h"

#include "../params/Parameters.h"

Maximizer::Maximizer (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    inputGainDb = apvts.getRawParameterValue (params::maxInputGain);
    ceilingDb   = apvts.getRawParameterValue (params::maxCeiling);
    releaseMs   = apvts.getRawParameterValue (params::maxRelease);
    clipDriveDb = apvts.getRawParameterValue (params::maxClipDrive);
}

void Maximizer::prepare (const juce::dsp::ProcessSpec& spec)
{
    limiter.prepare (spec.sampleRate, (int) spec.numChannels, (int) spec.maximumBlockSize);
    inputGain.reset (spec.sampleRate, 0.01);
    inputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (inputGainDb->load()));
}

void Maximizer::reset()
{
    limiter.reset();
}

void Maximizer::process (juce::AudioBuffer<float>& buffer)
{
    const int numSamples  = buffer.getNumSamples();
    const int numChannels = juce::jmin (buffer.getNumChannels(), 8);

    // Push parameter values to the sub-processors (cheap; done per block).
    inputGain.setTargetValue (juce::Decibels::decibelsToGain (inputGainDb->load()));
    clipper.setDriveDb (clipDriveDb->load());
    limiter.setCeilingDb (ceilingDb->load());
    limiter.setReleaseMs (releaseMs->load());

    float* ptr[8];
    for (int c = 0; c < numChannels; ++c)
        ptr[c] = buffer.getWritePointer (c);

    const bool clipping = clipper.isActive();

    for (int i = 0; i < numSamples; ++i)
    {
        const float g = inputGain.getNextValue();
        for (int c = 0; c < numChannels; ++c)
        {
            float x = ptr[c][i] * g;
            if (clipping)
                x = clipper.processSample (x);
            ptr[c][i] = x;
        }
    }

    limiter.process (buffer);
}
