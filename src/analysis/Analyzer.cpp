#include "Analyzer.h"

#include <cmath>

Analyzer::Analyzer() : juce::Thread ("rare-steak-analyzer") {}

Analyzer::~Analyzer() { stop(); }

void Analyzer::prepare (double sr, int channels, int maxBlockSize)
{
    stop();

    sampleRate  = sr;
    numChannels = juce::jmax (1, channels);

    // Ring large enough to absorb the gap between drains, even at 96 kHz with a
    // large host block. If the UI thread is ever starved we drop samples rather
    // than block the audio thread — acceptable for metering.
    capacity = juce::nextPowerOfTwo (juce::jmax (1 << 15, maxBlockSize * 8));
    ring.setSize (numChannels, capacity);
    ring.clear();
    fifo.setTotalSize (capacity);
    fifo.reset();

    scratch.setSize (numChannels, chunkSize);

    loudness.prepare (sr, numChannels);
    spectrum.prepare (sr);

    {
        const juce::ScopedLock sl (resultsLock);
        results = AnalysisResults{};
        results.sampleRate = sr;
        results.spectrumDb.assign ((size_t) SpectrumAnalyzer::numBins, -120.0f);
    }

    prepared.store (true);
    startThread (juce::Thread::Priority::low);
}

void Analyzer::stop()
{
    prepared.store (false);
    stopThread (1000);
}

void Analyzer::pushAudio (const juce::AudioBuffer<float>& buffer)
{
    if (! prepared.load())
        return;

    const int n = buffer.getNumSamples();
    const int srcChans = buffer.getNumChannels();

    int s1, sz1, s2, sz2;
    fifo.prepareToWrite (n, s1, sz1, s2, sz2);

    for (int ch = 0; ch < numChannels; ++ch)
    {
        const int srcCh = juce::jmin (ch, srcChans - 1);
        if (sz1 > 0) ring.copyFrom (ch, s1, buffer, srcCh, 0,   sz1);
        if (sz2 > 0) ring.copyFrom (ch, s2, buffer, srcCh, sz1, sz2);
    }

    fifo.finishedWrite (sz1 + sz2);
}

void Analyzer::run()
{
    while (! threadShouldExit())
    {
        if (resetRequested.exchange (false))
        {
            loudness.reset();
            spectrum.reset();
            accSumSq = accMidSq = accSideSq = 0.0;
            accPeak = 0.0f;
            accCount = 0;
        }

        drainAndProcess();
        wait (15);
    }
}

void Analyzer::drainAndProcess()
{
    const float* ptrs[8];
    const int chans = juce::jmin (numChannels, 8);

    int available = fifo.getNumReady();
    while (available > 0)
    {
        const int toRead = juce::jmin (available, chunkSize);

        int s1, sz1, s2, sz2;
        fifo.prepareToRead (toRead, s1, sz1, s2, sz2);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            if (sz1 > 0) scratch.copyFrom (ch, 0,   ring, ch, s1, sz1);
            if (sz2 > 0) scratch.copyFrom (ch, sz1, ring, ch, s2, sz2);
        }

        const int got = sz1 + sz2;
        for (int ch = 0; ch < chans; ++ch)
            ptrs[ch] = scratch.getReadPointer (ch);

        loudness.process (ptrs, chans, got);
        spectrum.process (ptrs, chans, got);

        // Accumulate crest factor / stereo width over the measurement window.
        for (int i = 0; i < got; ++i)
        {
            for (int c = 0; c < chans; ++c)
            {
                const float x = ptrs[c][i];
                accSumSq += (double) x * x;
                accPeak = juce::jmax (accPeak, std::abs (x));
            }

            if (chans >= 2)
            {
                const float mid  = 0.5f * (ptrs[0][i] + ptrs[1][i]);
                const float side = 0.5f * (ptrs[0][i] - ptrs[1][i]);
                accMidSq  += (double) mid * mid;
                accSideSq += (double) side * side;
            }
        }
        accCount += (juce::int64) got * chans;

        fifo.finishedRead (got);
        available -= got;
    }

    // Publish a fresh snapshot for the UI.
    const float m  = (float) loudness.getMomentaryLufs();
    const float s  = (float) loudness.getShortTermLufs();
    const float i  = (float) loudness.getIntegratedLufs();
    const float tp = (float) loudness.getTruePeakDb();
    const bool  hasSpec = spectrum.hasData();

    const double rms = accCount > 0 ? std::sqrt (accSumSq / (double) accCount) : 0.0;
    const float crest = (rms > 1.0e-9 && accPeak > 0.0f)
                      ? (float) (20.0 * std::log10 ((double) accPeak / rms)) : 0.0f;
    const float width = accMidSq > 1.0e-12
                      ? (float) std::sqrt (accSideSq / accMidSq) : 0.0f;

    const juce::ScopedLock sl (resultsLock);
    results.momentaryLufs  = m;
    results.shortTermLufs  = s;
    results.integratedLufs = i;
    results.truePeakDb     = tp;
    results.crestFactorDb  = crest;
    results.widthRatio     = width;
    results.hasSpectrum    = hasSpec;
    if (hasSpec)
        spectrum.copyMagnitudesDb (results.spectrumDb);
}

AnalysisResults Analyzer::getResults() const
{
    const juce::ScopedLock sl (resultsLock);
    return results;
}
