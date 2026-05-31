#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <cmath>

//==============================================================================
/** A single biquad section (transposed direct form II), up to 2 channels.

    Coefficients are computed in place with the RBJ "Audio EQ Cookbook" formulae,
    so changing the response allocates nothing and is realtime-safe — unlike the
    juce::dsp::IIR coefficient factories, which return heap-allocated objects.
*/
class Biquad
{
public:
    static constexpr int maxChannels = 2;

    void reset() noexcept
    {
        for (int ch = 0; ch < maxChannels; ++ch)
            z1[ch] = z2[ch] = 0.0f;
    }

    void setPeak (double sampleRate, double freq, double q, double gainDb) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        double cosw, alpha; omega (sampleRate, freq, q, cosw, alpha);
        normalise (1.0 + alpha * A, -2.0 * cosw, 1.0 - alpha * A,
                   1.0 + alpha / A, -2.0 * cosw, 1.0 - alpha / A);
    }

    void setLowShelf (double sampleRate, double freq, double q, double gainDb) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        double cosw, alpha; omega (sampleRate, freq, q, cosw, alpha);
        const double beta = 2.0 * std::sqrt (A) * alpha;
        normalise (A * ((A + 1.0) - (A - 1.0) * cosw + beta),
                   2.0 * A * ((A - 1.0) - (A + 1.0) * cosw),
                   A * ((A + 1.0) - (A - 1.0) * cosw - beta),
                   (A + 1.0) + (A - 1.0) * cosw + beta,
                   -2.0 * ((A - 1.0) + (A + 1.0) * cosw),
                   (A + 1.0) + (A - 1.0) * cosw - beta);
    }

    void setHighShelf (double sampleRate, double freq, double q, double gainDb) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        double cosw, alpha; omega (sampleRate, freq, q, cosw, alpha);
        const double beta = 2.0 * std::sqrt (A) * alpha;
        normalise (A * ((A + 1.0) + (A - 1.0) * cosw + beta),
                   -2.0 * A * ((A - 1.0) + (A + 1.0) * cosw),
                   A * ((A + 1.0) + (A - 1.0) * cosw - beta),
                   (A + 1.0) - (A - 1.0) * cosw + beta,
                   2.0 * ((A - 1.0) - (A + 1.0) * cosw),
                   (A + 1.0) - (A - 1.0) * cosw - beta);
    }

    void setHighPass (double sampleRate, double freq, double q) noexcept
    {
        double cosw, alpha; omega (sampleRate, freq, q, cosw, alpha);
        normalise ((1.0 + cosw) / 2.0, -(1.0 + cosw), (1.0 + cosw) / 2.0,
                   1.0 + alpha, -2.0 * cosw, 1.0 - alpha);
    }

    void setIdentity() noexcept
    {
        b0 = 1.0f; b1 = b2 = a1 = a2 = 0.0f;
    }

    void processBlock (juce::AudioBuffer<float>& buffer, int numChannels) noexcept
    {
        const int n = buffer.getNumSamples();
        const int ch = juce::jmin (numChannels, maxChannels);

        for (int c = 0; c < ch; ++c)
        {
            float s1 = z1[c], s2 = z2[c];
            float* p = buffer.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                const float x = p[i];
                const float y = b0 * x + s1;
                s1 = b1 * x - a1 * y + s2;
                s2 = b2 * x - a2 * y;
                p[i] = y;
            }
            z1[c] = s1; z2[c] = s2;
        }
    }

    float processSample (int channel, float x) noexcept
    {
        const float y = b0 * x + z1[channel];
        z1[channel] = b1 * x - a1 * y + z2[channel];
        z2[channel] = b2 * x - a2 * y;
        return y;
    }

private:
    static void omega (double sampleRate, double freq, double q,
                       double& cosw, double& alpha) noexcept
    {
        const double w0 = 2.0 * juce::MathConstants<double>::pi
                        * juce::jlimit (10.0, sampleRate * 0.49, freq) / sampleRate;
        cosw  = std::cos (w0);
        alpha = std::sin (w0) / (2.0 * juce::jmax (0.05, q));
    }

    void normalise (double b0_, double b1_, double b2_,
                    double a0_, double a1_, double a2_) noexcept
    {
        const double inv = 1.0 / a0_;
        b0 = (float) (b0_ * inv);
        b1 = (float) (b1_ * inv);
        b2 = (float) (b2_ * inv);
        a1 = (float) (a1_ * inv);
        a2 = (float) (a2_ * inv);
    }

    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1[maxChannels] {};
    float z2[maxChannels] {};
};
