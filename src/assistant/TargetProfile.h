#pragma once

#include <array>
#include <cmath>

//==============================================================================
/** A mastering target the Assistant matches toward: a relative tonal-balance
    curve plus loudness, width, dynamics, and character goals.

    The tonal curve is relative dB at log-spaced frequencies, referenced so ~1 kHz
    sits near 0. It is "just numbers" — community-contributable, and derivable by
    analysing reference audio (the learn-from-reference path) without copying it.
*/
struct TargetProfile
{
    const char* name = "";
    float targetLufs       = -14.0f; // integrated
    float targetWidthRatio = 0.45f;  // side/mid energy ratio
    float targetCrestDb    = 11.0f;  // desired peak-to-RMS; drives compression amount
    float defaultSatDrive  = 2.0f;   // dB of harmonic character to add

    static constexpr int numPoints = 9;
    std::array<float, numPoints> freqs   {};
    std::array<float, numPoints> gainsDb {};

    /** Target relative level (dB) at an arbitrary frequency, log-frequency
        interpolated and flat outside the defined range. */
    float targetDbAt (float f) const
    {
        if (f <= freqs[0])               return gainsDb[0];
        if (f >= freqs[numPoints - 1])   return gainsDb[numPoints - 1];

        for (int i = 1; i < numPoints; ++i)
        {
            if (f <= freqs[(size_t) i])
            {
                const float t = (std::log (f) - std::log (freqs[(size_t) i - 1]))
                              / (std::log (freqs[(size_t) i]) - std::log (freqs[(size_t) i - 1]));
                return gainsDb[(size_t) i - 1] + t * (gainsDb[(size_t) i] - gainsDb[(size_t) i - 1]);
            }
        }
        return gainsDb[(size_t) (numPoints - 1)];
    }
};

namespace targets
{
    // Hip-hop: strong but controlled lows, a slight low-mid (mud) scoop, gentle
    // vocal presence at 2-4 kHz, and smooth, un-hyped highs with a touch of warmth
    // on top — the Alchemist/Mike Dean common ground. Tuned by ear from here.
    inline constexpr std::array<float, TargetProfile::numPoints> kHipHopFreqs
        { 40.0f, 100.0f, 250.0f, 500.0f, 1000.0f, 2500.0f, 4000.0f, 8000.0f, 14000.0f };
    inline constexpr std::array<float, TargetProfile::numPoints> kHipHopGains
        {  3.0f,   2.0f,   0.0f,  -1.0f,    0.0f,    0.5f,    0.5f,   -0.5f,    -1.5f };

    inline const TargetProfile hipHopStreaming {
        "Hip-Hop (Streaming)", -14.0f, 0.45f, 11.0f, 2.0f, kHipHopFreqs, kHipHopGains
    };

    inline const TargetProfile hipHopLoud {
        "Hip-Hop (Loud)", -8.0f, 0.45f, 10.0f, 3.0f, kHipHopFreqs, kHipHopGains
    };
}
