// Offline DSP test harness for rare-steak.
//
// A deliberately tiny assert-based runner (no framework). Each phase appends
// checks here; the executable returns non-zero if any check fails, so it slots
// straight into CI.

#include "analysis/LoudnessMeter.h"
#include "analysis/SpectrumAnalyzer.h"

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace
{
    int failures = 0;
    int checks   = 0;

    void check (bool cond, const std::string& name)
    {
        ++checks;
        if (cond) { std::cout << "  ok   : " << name << "\n"; }
        else      { std::cout << "  FAIL : " << name << "\n"; ++failures; }
    }

    void checkNear (double a, double b, double tol, const std::string& name)
    {
        ++checks;
        const double d = std::abs (a - b);
        if (d <= tol) { std::cout << "  ok   : " << name << " (" << a << ")\n"; }
        else { std::cout << "  FAIL : " << name << "  got " << a << " expected " << b
                         << " (|d|=" << d << " > " << tol << ")\n"; ++failures; }
    }

    constexpr double pi = 3.14159265358979323846;

    // Build a planar stereo sine of the given length.
    std::vector<std::vector<float>> makeSine (double freq, double sr, int numSamples,
                                              float amplitude, double phase = 0.0)
    {
        std::vector<std::vector<float>> buf (2, std::vector<float> ((size_t) numSamples));
        for (int n = 0; n < numSamples; ++n)
        {
            const float s = amplitude * (float) std::sin (2.0 * pi * freq * n / sr + phase);
            buf[0][(size_t) n] = s;
            buf[1][(size_t) n] = s;
        }
        return buf;
    }

    // Feed a planar buffer through a meter in small chunks (as the real Analyzer would).
    void feed (LoudnessMeter& m, const std::vector<std::vector<float>>& buf, int chunk = 480)
    {
        const int n = (int) buf[0].size();
        for (int i = 0; i < n; i += chunk)
        {
            const int len = std::min (chunk, n - i);
            const float* ptrs[2] = { buf[0].data() + i, buf[1].data() + i };
            m.process (ptrs, 2, len);
        }
    }

    double integratedOf (double freq, double sr, double seconds, float amp)
    {
        LoudnessMeter m;
        m.prepare (sr, 2);
        feed (m, makeSine (freq, sr, (int) (sr * seconds), amp));
        return m.getIntegratedLufs();
    }
}

//==============================================================================
static void testLoudness()
{
    std::cout << "[LoudnessMeter]\n";
    const double sr = 48000.0;

    // Relative accuracy: halving amplitude must drop integrated loudness by ~6.02 LU,
    // independent of K-weighting. This is the strongest scaling check.
    const double lufsHalf    = integratedOf (1000.0, sr, 3.0, 0.5f);
    const double lufsQuarter = integratedOf (1000.0, sr, 3.0, 0.25f);
    checkNear (lufsHalf - lufsQuarter, 6.02, 0.25, "half amplitude => -6 LU");

    // Sanity: a -6 dBFS 1 kHz tone lands in a believable LUFS band.
    check (lufsHalf > -12.0 && lufsHalf < -2.0, "1 kHz @ -6 dBFS integrated in plausible range");

    // Silence reports the documented floor, not garbage.
    {
        LoudnessMeter m; m.prepare (sr, 2);
        std::vector<std::vector<float>> silence (2, std::vector<float> ((size_t) (sr * 1.0), 0.0f));
        feed (m, silence);
        check (m.getIntegratedLufs() <= LoudnessMeter::silenceLufs + 0.01, "silence => silence floor");
    }

    // True peak of a full-scale tone is ~0 dBTP.
    {
        LoudnessMeter m; m.prepare (sr, 2);
        feed (m, makeSine (1000.0, sr, (int) sr, 1.0f));
        checkNear (m.getTruePeakDb(), 0.0, 1.0, "full-scale tone => ~0 dBTP");
    }

    // Inter-sample peaks: a tone at fs/4 phase-shifted so every SAMPLE sits at
    // 0.707 (-3 dBFS) while the true waveform peaks at full scale. A true-peak
    // meter must report ~0 dBTP, well above the -3 dBFS sample peak.
    {
        LoudnessMeter m; m.prepare (sr, 2);
        feed (m, makeSine (sr / 4.0, sr, (int) sr, 1.0f, pi / 4.0));
        const double tp = m.getTruePeakDb();
        check (tp > -1.5, "inter-sample peak detected above sample peak");
    }
}

//==============================================================================
static void testSpectrum()
{
    std::cout << "[SpectrumAnalyzer]\n";
    const double sr = 48000.0;

    SpectrumAnalyzer sa;
    sa.prepare (sr);

    // Feed plenty of frames of a 1 kHz tone.
    const double freq = 1000.0;
    const int total = SpectrumAnalyzer::fftSize * 20;
    auto sine = makeSine (freq, sr, total, 0.5f);
    const float* ptrs[2] = { sine[0].data(), sine[1].data() };
    sa.process (ptrs, 2, total);

    check (sa.hasData(), "spectrum accumulated frames");

    std::vector<float> mags;
    sa.copyMagnitudesDb (mags);

    int peakBin = 0;
    for (int b = 1; b < (int) mags.size(); ++b)
        if (mags[(size_t) b] > mags[(size_t) peakBin])
            peakBin = b;

    const double peakFreq = SpectrumAnalyzer::binToFrequency (peakBin, sr);
    checkNear (peakFreq, freq, 1.5 * sr / SpectrumAnalyzer::fftSize, "spectral peak at 1 kHz");
}

//==============================================================================
int main()
{
    std::cout << "rare-steak test harness\n=======================\n";

    testLoudness();
    testSpectrum();

    std::cout << "=======================\n"
              << (failures == 0 ? "ALL PASSED" : "FAILED")
              << "  (" << (checks - failures) << "/" << checks << " checks)\n";
    return failures == 0 ? 0 : 1;
}
