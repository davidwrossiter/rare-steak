#pragma once

#include <vector>

//==============================================================================
/** ITU-R BS.1770 / EBU R128 loudness + true-peak measurement.

    A thin wrapper over libebur128 (the reference implementation). It is NOT
    real-time safe — libebur128 allocates internally — so it must be driven from
    a non-audio thread (the Analyzer's background thread), fed by a lock-free FIFO.

    Input is planar float (one pointer per channel); it is interleaved internally
    because libebur128 expects interleaved frames.
*/
class LoudnessMeter
{
public:
    LoudnessMeter() = default;
    ~LoudnessMeter();

    LoudnessMeter (const LoudnessMeter&) = delete;
    LoudnessMeter& operator= (const LoudnessMeter&) = delete;

    void prepare (double sampleRate, int numChannels);
    void reset();   // clears integrated/true-peak history

    /** Feed audio. May be called with any block size. */
    void process (const float* const* channelData, int numChannels, int numSamples);

    double getMomentaryLufs()  const; // 400 ms window
    double getShortTermLufs()  const; // 3 s window
    double getIntegratedLufs() const; // gated, since last reset
    double getTruePeakDb()     const; // max true peak across channels, in dBTP

    bool isPrepared() const noexcept { return state != nullptr; }

    /** Reported when a measurement has no signal above the gating threshold. */
    static constexpr double silenceLufs = -100.0;

private:
    void destroy();

    void* state = nullptr; // opaque ebur128_state*, cast in the .cpp
    int channels = 0;
    double sampleRate = 0.0;
    std::vector<float> interleaved; // scratch buffer, grown as needed
};
