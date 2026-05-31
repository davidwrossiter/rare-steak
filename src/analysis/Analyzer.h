#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include "LoudnessMeter.h"
#include "SpectrumAnalyzer.h"

#include <atomic>
#include <vector>

//==============================================================================
/** A snapshot of everything the analysis path measures. Copied out under a lock
    for the UI; never read directly from the audio thread. */
struct AnalysisResults
{
    float momentaryLufs  = LoudnessMeter::silenceLufs;
    float shortTermLufs  = LoudnessMeter::silenceLufs;
    float integratedLufs = LoudnessMeter::silenceLufs;
    float truePeakDb     = -120.0f;
    bool  hasSpectrum    = false;
    double sampleRate    = 0.0;
    std::vector<float> spectrumDb; // SpectrumAnalyzer::numBins entries
};

//==============================================================================
/** Owns the measurement path and the realtime contract boundary.

    The audio thread calls pushAudio() — a lock-free write into a ring buffer.
    A low-priority background thread drains the ring and feeds the (non-RT-safe)
    LoudnessMeter and SpectrumAnalyzer, publishing an AnalysisResults snapshot
    under a lock that only the analysis and UI threads ever touch. The audio
    thread never locks and never allocates.
*/
class Analyzer : private juce::Thread
{
public:
    Analyzer();
    ~Analyzer() override;

    void prepare (double sampleRate, int numChannels, int maxBlockSize);
    void stop(); // call from releaseResources

    /** AUDIO THREAD. Lock-free, allocation-free. */
    void pushAudio (const juce::AudioBuffer<float>& buffer);

    /** UI THREAD. Returns a snapshot copy. */
    AnalysisResults getResults() const;

    /** Clears integrated loudness / true-peak history (transport restart, or a
        fresh Assistant capture). Safe to call from any non-audio thread. */
    void resetMeasurement() { resetRequested.store (true); }

private:
    void run() override;
    void drainAndProcess();

    juce::AbstractFifo fifo { 1 };
    juce::AudioBuffer<float> ring;     // numChannels x capacity
    juce::AudioBuffer<float> scratch;  // contiguous chunk handed to the meters
    int capacity = 0;
    int numChannels = 0;
    double sampleRate = 0.0;

    static constexpr int chunkSize = 1024;

    LoudnessMeter loudness;
    SpectrumAnalyzer spectrum;

    mutable juce::CriticalSection resultsLock;
    AnalysisResults results;

    std::atomic<bool> prepared { false };
    std::atomic<bool> resetRequested { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Analyzer)
};
