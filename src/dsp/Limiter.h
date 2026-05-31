#pragma once

#include <juce_dsp/juce_dsp.h>

#include "SlidingMaximum.h"

#include <atomic>
#include <vector>

//==============================================================================
/** Look-ahead, true-peak brickwall limiter.

    Limiting is performed in a 4x-oversampled domain so inter-sample peaks are
    caught, then the signal is decimated back. Channels are gain-linked (one gain
    for the whole frame) to preserve the stereo image. A sliding-window maximum
    provides the look-ahead: the gain is fully reduced by the time a peak reaches
    the (delayed) output, so transients are caught without overshoot or the
    "pumping" of a feedback limiter.

    Realtime-safe: all buffers are sized in prepare(); process() does no
    allocation and takes no locks.
*/
class Limiter
{
public:
    Limiter() = default;

    void prepare (double sampleRate, int numChannels, int maxBlockSize);
    void reset();

    void setCeilingDb (float dB) noexcept;
    void setReleaseMs (float ms) noexcept;

    /** Limits in place. */
    void process (juce::AudioBuffer<float>& buffer);

    /** Total added latency in (base-rate) samples: oversampling + look-ahead. */
    int getLatencySamples() const noexcept { return latencySamples; }

    /** Most recent gain reduction, in dB (<= 0), for metering. */
    float getGainReductionDb() const noexcept { return gainReductionDb.load(); }

    static constexpr int oversamplingFactor = 4; // 2 stages

private:
    void recomputeCoefficients();

    std::unique_ptr<juce::dsp::Oversampling<float>> os; // built in prepare()

    double baseSampleRate = 44100.0;
    double osSampleRate = 176400.0;
    int numChannels = 2;

    float ceilingLinear = 0.891251f; // -1 dBFS
    float releaseMs = 100.0f;

    // Look-ahead, in oversampled samples.
    int lookaheadOs = 0;
    int latencySamples = 0;

    SlidingMaximum slidingMax;

    // Delay line (oversampled), one row per channel.
    std::vector<std::vector<float>> delay;
    int delayPos = 0;

    float gain = 1.0f;
    float attackCoeff = 0.0f;
    float releaseCoeff = 0.0f;

    std::atomic<float> gainReductionDb { 0.0f };
};
