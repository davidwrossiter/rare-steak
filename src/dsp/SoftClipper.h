#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <cmath>

//==============================================================================
/** Stateless soft clipper. Linear below a threshold, then tanh-rounded up to
    full scale — so it adds harmonic "character" and shaves peaks (the classic
    clip-before-the-limiter trick) without ever exceeding 0 dBFS.

    Drive is expressed in dB below full scale where rounding begins: 0 dB = off
    (transparent), larger values clip more of the signal.
*/
class SoftClipper
{
public:
    void setDriveDb (float driveDb) noexcept
    {
        threshold = driveDb <= 0.001f ? 1.0f
                                      : juce::Decibels::decibelsToGain (-driveDb);
    }

    float processSample (float x) const noexcept
    {
        if (threshold >= 0.999f)
            return x;

        const float a = std::abs (x);
        if (a <= threshold)
            return x;

        const float headroom = 1.0f - threshold;
        const float shaped = threshold + headroom * std::tanh ((a - threshold) / headroom);
        return std::copysign (shaped, x);
    }

    bool isActive() const noexcept { return threshold < 0.999f; }

private:
    float threshold = 1.0f; // 1.0 == disabled
};
