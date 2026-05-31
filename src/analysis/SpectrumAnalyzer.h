#pragma once

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <vector>

//==============================================================================
/** Long-term average magnitude spectrum via overlap-free FFT framing.

    Audio is mono-summed, windowed, transformed, and the per-bin power is
    exponentially averaged over time. The smoothed average is exactly the
    "tonal balance" the Assistant later compares against a target curve.

    Like LoudnessMeter, this is driven from the Analyzer's background thread,
    never the audio thread.
*/
class SpectrumAnalyzer
{
public:
    static constexpr int fftOrder = 12;          // 4096-point FFT
    static constexpr int fftSize  = 1 << fftOrder;
    static constexpr int numBins  = fftSize / 2;

    SpectrumAnalyzer();

    void prepare (double sampleRate);
    void reset();

    void process (const float* const* channelData, int numChannels, int numSamples);

    /** Copies the current smoothed magnitude spectrum (in dB) into out. */
    void copyMagnitudesDb (std::vector<float>& out) const;

    double getSampleRate() const noexcept { return sampleRate; }
    bool hasData() const noexcept { return framesAccumulated > 0; }

    static double binToFrequency (int bin, double sr) noexcept
    {
        return (double) bin * sr / (double) fftSize;
    }

private:
    void computeFrame();

    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;

    std::array<float, fftSize>     inputFifo {};
    std::array<float, fftSize * 2> fftData {};
    int fifoIndex = 0;

    std::array<float, numBins> avgPower {}; // smoothed linear power per bin
    int framesAccumulated = 0;

    double sampleRate = 44100.0;
    float smoothing = 0.25f; // exponential averaging coefficient per frame
};
