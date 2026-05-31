#include "SpectrumAnalyzer.h"

#include <cmath>

SpectrumAnalyzer::SpectrumAnalyzer()
    : fft (fftOrder),
      window ((size_t) fftSize, juce::dsp::WindowingFunction<float>::hann)
{
}

void SpectrumAnalyzer::prepare (double sr)
{
    sampleRate = sr;
    reset();
}

void SpectrumAnalyzer::reset()
{
    inputFifo.fill (0.0f);
    avgPower.fill (0.0f);
    fifoIndex = 0;
    framesAccumulated = 0;
}

void SpectrumAnalyzer::process (const float* const* channelData, int numChannels, int numSamples)
{
    if (numChannels <= 0)
        return;

    const float norm = 1.0f / (float) numChannels;

    for (int n = 0; n < numSamples; ++n)
    {
        float monoSum = 0.0f;
        for (int c = 0; c < numChannels; ++c)
            monoSum += channelData[c][n];
        monoSum *= norm;

        inputFifo[(size_t) fifoIndex] = monoSum;
        if (++fifoIndex == fftSize)
        {
            computeFrame();
            fifoIndex = 0;
        }
    }
}

void SpectrumAnalyzer::computeFrame()
{
    std::copy (inputFifo.begin(), inputFifo.end(), fftData.begin());
    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);

    window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    const bool first = (framesAccumulated == 0);
    for (int b = 0; b < numBins; ++b)
    {
        const float mag   = fftData[(size_t) b];
        const float power = mag * mag;
        avgPower[(size_t) b] = first ? power
                                     : avgPower[(size_t) b] * (1.0f - smoothing) + power * smoothing;
    }
    ++framesAccumulated;
}

void SpectrumAnalyzer::copyMagnitudesDb (std::vector<float>& out) const
{
    out.resize ((size_t) numBins);

    // Normalise so the window/FFT gain doesn't shift the curve, then express as
    // dB. The absolute offset is irrelevant for tonal matching (shape is what
    // matters), but we keep it physically sensible.
    constexpr float scale = 2.0f / (float) fftSize;

    for (int b = 0; b < numBins; ++b)
    {
        const float mag = std::sqrt (avgPower[(size_t) b]) * scale;
        out[(size_t) b] = mag > 1.0e-6f ? 20.0f * std::log10 (mag) : -120.0f;
    }
}
