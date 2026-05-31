#include "Limiter.h"

#include <cmath>

namespace
{
    // Limit a hair under the requested ceiling: covers the tiny reconstruction
    // ripple the decimation filter can add after limiting in the oversampled
    // domain, so the *output* true peak stays at or below the ceiling.
    constexpr float kSafetyMarginDb = -0.1f;
}

void Limiter::prepare (double sampleRate, int channels, int maxBlockSize)
{
    baseSampleRate = sampleRate;
    numChannels    = juce::jmax (1, channels);
    osSampleRate   = sampleRate * oversamplingFactor;

    using FilterType = juce::dsp::Oversampling<float>::FilterType;
    os = std::make_unique<juce::dsp::Oversampling<float>> (
            (size_t) numChannels,
            2,                                   // 2 stages => 4x
            FilterType::filterHalfBandFIREquiripple,
            true,                                // maximum quality (linear phase)
            true);                               // integer latency
    os->initProcessing ((size_t) juce::jmax (1, maxBlockSize));

    const int lookaheadBase = juce::jmax (1, (int) std::lround (0.0015 * baseSampleRate));
    lookaheadOs = lookaheadBase * oversamplingFactor;

    slidingMax.prepare (lookaheadOs + 1);

    delay.assign ((size_t) numChannels, std::vector<float> ((size_t) lookaheadOs, 0.0f));
    delayPos = 0;
    gain = 1.0f;

    latencySamples = (int) std::lround (os->getLatencyInSamples()) + lookaheadBase;

    recomputeCoefficients();
    gainReductionDb.store (0.0f);
}

void Limiter::reset()
{
    if (os != nullptr)
        os->reset();

    for (auto& row : delay)
        std::fill (row.begin(), row.end(), 0.0f);

    delayPos = 0;
    gain = 1.0f;
    slidingMax.reset();
    gainReductionDb.store (0.0f);
}

void Limiter::setCeilingDb (float dB) noexcept
{
    ceilingLinear = juce::Decibels::decibelsToGain (dB);
}

void Limiter::setReleaseMs (float ms) noexcept
{
    releaseMs = juce::jmax (1.0f, ms);
    recomputeCoefficients();
}

void Limiter::recomputeCoefficients()
{
    // Attack reaches the target well within the look-ahead window; the sliding
    // maximum guarantees the window already "sees" the upcoming peak.
    const float attackTau = juce::jmax (1.0f, (float) lookaheadOs / 5.0f);
    attackCoeff = std::exp (-1.0f / attackTau);

    const float releaseTau = juce::jmax (1.0f, releaseMs * 0.001f * (float) osSampleRate);
    releaseCoeff = std::exp (-1.0f / releaseTau);
}

void Limiter::process (juce::AudioBuffer<float>& buffer)
{
    if (os == nullptr || lookaheadOs <= 0)
        return;

    juce::dsp::AudioBlock<float> block =
        juce::dsp::AudioBlock<float> (buffer).getSubsetChannelBlock (0, (size_t) numChannels);
    auto osBlock = os->processSamplesUp (block);

    const int osN = (int) osBlock.getNumSamples();
    const int ch  = juce::jmin ((int) osBlock.getNumChannels(), numChannels, 8);

    float* osPtr[8];
    for (int c = 0; c < ch; ++c)
        osPtr[c] = osBlock.getChannelPointer ((size_t) c);

    const float limitCeil = ceilingLinear * juce::Decibels::decibelsToGain (kSafetyMarginDb);
    float minGain = 1.0f;

    for (int i = 0; i < osN; ++i)
    {
        float peak = 0.0f;
        for (int c = 0; c < ch; ++c)
            peak = juce::jmax (peak, std::abs (osPtr[c][i]));

        const float windowedPeak = slidingMax.process (peak);
        const float target = (windowedPeak > limitCeil) ? (limitCeil / windowedPeak) : 1.0f;

        // Coupled attack/release smoothing of the gain.
        const float coeff = (target < gain) ? attackCoeff : releaseCoeff;
        gain = coeff * gain + (1.0f - coeff) * target;

        minGain = juce::jmin (minGain, gain);

        for (int c = 0; c < ch; ++c)
        {
            float* d = delay[(size_t) c].data();
            const float in = osPtr[c][i];
            osPtr[c][i] = d[delayPos] * gain;
            d[delayPos] = in;
        }

        if (++delayPos >= lookaheadOs)
            delayPos = 0;
    }

    os->processSamplesDown (block);

    gainReductionDb.store (juce::Decibels::gainToDecibels (minGain, -60.0f));
}
