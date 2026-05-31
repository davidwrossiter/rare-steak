#include "LoudnessMeter.h"

#include <ebur128.h>

#include <algorithm>
#include <cmath>

namespace
{
    double sanitiseLufs (double v)
    {
        // libebur128 returns -HUGE_VAL when nothing is above the gating threshold.
        return std::isfinite (v) ? v : LoudnessMeter::silenceLufs;
    }

    double linearToDb (double linear)
    {
        return linear > 0.0 ? 20.0 * std::log10 (linear) : -200.0;
    }
}

LoudnessMeter::~LoudnessMeter() { destroy(); }

void LoudnessMeter::destroy()
{
    if (state != nullptr)
    {
        auto* st = static_cast<ebur128_state*> (state);
        ebur128_destroy (&st);
        state = nullptr;
    }
}

void LoudnessMeter::prepare (double sr, int numChannels)
{
    destroy();

    sampleRate = sr;
    channels   = std::max (1, numChannels);

    const int mode = EBUR128_MODE_M | EBUR128_MODE_S | EBUR128_MODE_I
                   | EBUR128_MODE_TRUE_PEAK | EBUR128_MODE_HISTOGRAM;

    state = ebur128_init ((unsigned int) channels,
                          (unsigned long) std::lround (sr),
                          mode);

    interleaved.assign ((size_t) channels * 512u, 0.0f);
}

void LoudnessMeter::reset()
{
    // Re-initialising is the cleanest way to clear the gated/true-peak history.
    if (sampleRate > 0.0)
        prepare (sampleRate, channels);
}

void LoudnessMeter::process (const float* const* channelData, int numChannels, int numSamples)
{
    if (state == nullptr || numSamples <= 0)
        return;

    auto* st = static_cast<ebur128_state*> (state);
    const int usable = std::min (numChannels, channels);

    interleaved.resize ((size_t) numSamples * (size_t) channels);

    for (int n = 0; n < numSamples; ++n)
        for (int c = 0; c < channels; ++c)
            interleaved[(size_t) n * (size_t) channels + (size_t) c]
                = (c < usable ? channelData[c][n] : 0.0f);

    ebur128_add_frames_float (st, interleaved.data(), (size_t) numSamples);
}

double LoudnessMeter::getMomentaryLufs() const
{
    double v = silenceLufs;
    if (state != nullptr)
        ebur128_loudness_momentary (static_cast<ebur128_state*> (state), &v);
    return sanitiseLufs (v);
}

double LoudnessMeter::getShortTermLufs() const
{
    double v = silenceLufs;
    if (state != nullptr)
        ebur128_loudness_shortterm (static_cast<ebur128_state*> (state), &v);
    return sanitiseLufs (v);
}

double LoudnessMeter::getIntegratedLufs() const
{
    double v = silenceLufs;
    if (state != nullptr)
        ebur128_loudness_global (static_cast<ebur128_state*> (state), &v);
    return sanitiseLufs (v);
}

double LoudnessMeter::getTruePeakDb() const
{
    if (state == nullptr)
        return -200.0;

    auto* st = static_cast<ebur128_state*> (state);
    double maxPeak = 0.0;
    for (int c = 0; c < channels; ++c)
    {
        double peak = 0.0;
        if (ebur128_true_peak (st, (unsigned int) c, &peak) == EBUR128_SUCCESS)
            maxPeak = std::max (maxPeak, peak);
    }
    return linearToDb (maxPeak);
}
