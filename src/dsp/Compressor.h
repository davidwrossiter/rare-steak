#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <cmath>

//==============================================================================
/** A simple feed-forward peak compressor with stereo-linked detection.

    Detection is the max across channels and the same gain is applied to every
    channel, so the stereo image never shifts — essential on a master bus.
    Allocation-free; one instance drives one band of the multiband dynamics.
*/
class Compressor
{
public:
    void prepare (double sr) noexcept
    {
        sampleRate = sr;
        reset();
    }

    void reset() noexcept
    {
        env = 0.0f;
        gainReductionDb.store (0.0f);
    }

    void setParameters (float thresholdDb, float ratioValue,
                        float attackMs, float releaseMs, float makeupDb) noexcept
    {
        threshDb  = thresholdDb;
        ratio     = juce::jmax (1.0f, ratioValue);
        attackCoeff  = std::exp (-1.0f / (juce::jmax (0.1f, attackMs)  * 0.001f * (float) sampleRate));
        releaseCoeff = std::exp (-1.0f / (juce::jmax (1.0f, releaseMs) * 0.001f * (float) sampleRate));
        makeupLin = juce::Decibels::decibelsToGain (makeupDb);
    }

    void process (juce::AudioBuffer<float>& buffer) noexcept
    {
        const int n  = buffer.getNumSamples();
        const int ch = juce::jmin (buffer.getNumChannels(), 2);

        float* p[2];
        for (int c = 0; c < ch; ++c)
            p[c] = buffer.getWritePointer (c);

        float minGain = 1.0f;

        for (int i = 0; i < n; ++i)
        {
            float level = 0.0f;
            for (int c = 0; c < ch; ++c)
                level = juce::jmax (level, std::abs (p[c][i]));

            const float coeff = level > env ? attackCoeff : releaseCoeff;
            env = coeff * env + (1.0f - coeff) * level;

            float gain = 1.0f;
            if (env > 1.0e-9f)
            {
                const float envDb = juce::Decibels::gainToDecibels (env);
                if (envDb > threshDb)
                {
                    const float compressedDb = threshDb + (envDb - threshDb) / ratio;
                    gain = juce::Decibels::decibelsToGain (compressedDb - envDb);
                }
            }

            minGain = juce::jmin (minGain, gain);

            const float total = gain * makeupLin;
            for (int c = 0; c < ch; ++c)
                p[c][i] *= total;
        }

        gainReductionDb.store (juce::Decibels::gainToDecibels (minGain, -60.0f));
    }

    float getGainReductionDb() const noexcept { return gainReductionDb.load(); }

private:
    double sampleRate = 44100.0;
    float env = 0.0f;
    float threshDb = 0.0f, ratio = 1.0f;
    float attackCoeff = 0.0f, releaseCoeff = 0.0f, makeupLin = 1.0f;
    std::atomic<float> gainReductionDb { 0.0f };
};
