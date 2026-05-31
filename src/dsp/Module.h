#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

//==============================================================================
/** A processing module in the mastering chain.

    The chain is a homogeneous list of these — no module gets a special case in
    the engine, so adding or reordering one costs nothing. Each module reads its
    own parameters from the shared APVTS; the Assistant configures a module
    purely by writing those parameters.
*/
class Module
{
public:
    virtual ~Module() = default;

    virtual void prepare (const juce::dsp::ProcessSpec& spec) = 0;
    virtual void reset() = 0;
    virtual void process (juce::AudioBuffer<float>& buffer) = 0;

    /** Latency this module adds, in samples. Summed across the chain and
        reported to the host. */
    virtual int getLatencySamples() const { return 0; }
};
