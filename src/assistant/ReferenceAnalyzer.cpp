#include "ReferenceAnalyzer.h"

#include "../analysis/SpectrumAnalyzer.h"
#include "../analysis/LoudnessMeter.h"

#include <cmath>

namespace reference
{

bool analyzeFile (const juce::File& file, TargetProfile& out)
{
    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;

    const double sr   = reader->sampleRate;
    const int    chans = juce::jmin ((int) reader->numChannels, 2);
    const juce::int64 length = reader->lengthInSamples;

    SpectrumAnalyzer spectrum;
    spectrum.prepare (sr);
    LoudnessMeter loudness;
    loudness.prepare (sr, chans);

    double sumSq = 0.0, midSq = 0.0, sideSq = 0.0;
    float  peak = 0.0f;
    juce::int64 count = 0;

    const int chunk = 8192;
    juce::AudioBuffer<float> buffer (juce::jmax (1, (int) reader->numChannels), chunk);

    for (juce::int64 pos = 0; pos < length; )
    {
        const int toRead = (int) juce::jmin ((juce::int64) chunk, length - pos);
        reader->read (&buffer, 0, toRead, pos, true, true);

        const float* ptrs[2];
        for (int c = 0; c < chans; ++c)
            ptrs[c] = buffer.getReadPointer (c);

        loudness.process (ptrs, chans, toRead);
        spectrum.process (ptrs, chans, toRead);

        for (int i = 0; i < toRead; ++i)
        {
            for (int c = 0; c < chans; ++c)
            {
                const float x = ptrs[c][i];
                sumSq += (double) x * x;
                peak = juce::jmax (peak, std::abs (x));
            }
            if (chans >= 2)
            {
                const float mid  = 0.5f * (ptrs[0][i] + ptrs[1][i]);
                const float side = 0.5f * (ptrs[0][i] - ptrs[1][i]);
                midSq  += (double) mid * mid;
                sideSq += (double) side * side;
            }
        }
        count += (juce::int64) toRead * chans;
        pos += toRead;
    }

    if (! spectrum.hasData())
        return false;

    std::vector<float> mags;
    spectrum.copyMagnitudesDb (mags);

    auto measuredDbAt = [&] (float f) -> float
    {
        const int numBins = (int) mags.size();
        const int fftSize = numBins * 2;
        int bLo = (int) std::round ((double) (f / 1.122f) * fftSize / sr);
        int bHi = (int) std::round ((double) (f * 1.122f) * fftSize / sr);
        bLo = juce::jlimit (1, numBins - 1, bLo);
        bHi = juce::jlimit (1, numBins - 1, bHi);
        if (bHi < bLo) bHi = bLo;
        double sum = 0.0;
        for (int b = bLo; b <= bHi; ++b) sum += mags[(size_t) b];
        return (float) (sum / (bHi - bLo + 1));
    };

    out.name = "Reference";
    out.freqs = targets::kHipHopFreqs;

    const float ref = measuredDbAt (1000.0f);
    for (int k = 0; k < TargetProfile::numPoints; ++k)
        out.gainsDb[(size_t) k] = juce::jlimit (-12.0f, 12.0f, measuredDbAt (out.freqs[(size_t) k]) - ref);

    const double rms = count > 0 ? std::sqrt (sumSq / (double) count) : 0.0;
    out.targetLufs       = (float) loudness.getIntegratedLufs();
    out.targetWidthRatio = midSq > 1.0e-12 ? (float) std::sqrt (sideSq / midSq) : 0.45f;
    out.targetCrestDb    = (rms > 1.0e-9 && peak > 0.0f) ? (float) (20.0 * std::log10 ((double) peak / rms)) : 11.0f;
    out.defaultSatDrive  = 2.0f; // saturation can't be inferred from a file; keep a gentle default

    if (out.targetLufs <= LoudnessMeter::silenceLufs + 1.0f)
        out.targetLufs = -14.0f;

    return true;
}

} // namespace reference
