// Offline DSP test harness for rare-steak.
//
// A deliberately tiny assert-based runner (no framework). Each phase appends
// checks here; the executable returns non-zero if any check fails, so it slots
// straight into CI.

#include "analysis/LoudnessMeter.h"
#include "analysis/SpectrumAnalyzer.h"
#include "dsp/Limiter.h"
#include "dsp/Biquad.h"
#include "dsp/LinkwitzRiley3.h"
#include "assistant/Assistant.h"
#include "assistant/TargetProfile.h"

#include <juce_audio_basics/juce_audio_basics.h>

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
namespace
{
    // Run a planar signal through the limiter, in blocks, in place.
    void runLimiter (Limiter& lim, juce::AudioBuffer<float>& buf, int block)
    {
        const int n = buf.getNumSamples();
        for (int i = 0; i < n; i += block)
        {
            const int len = std::min (block, n - i);
            juce::AudioBuffer<float> sub (buf.getArrayOfWritePointers(),
                                          buf.getNumChannels(), i, len);
            lim.process (sub);
        }
    }

    double outputTruePeakDb (const juce::AudioBuffer<float>& buf, double sr)
    {
        LoudnessMeter m;
        m.prepare (sr, 2);
        const float* ptrs[2] = { buf.getReadPointer (0), buf.getReadPointer (1) };
        m.process (ptrs, 2, buf.getNumSamples());
        return m.getTruePeakDb();
    }
}

static void testLimiter()
{
    std::cout << "[Limiter]\n";
    const double sr = 48000.0;
    const int N = (int) sr; // 1 second
    const int block = 512;
    const float ceilingDb = -1.0f;

    // Hot input: 1 kHz sine at +3.5 dBFS, well over the ceiling.
    {
        Limiter lim;
        lim.prepare (sr, 2, block);
        lim.setCeilingDb (ceilingDb);
        lim.setReleaseMs (100.0f);

        auto sine = makeSine (1000.0, sr, N, 1.5f);
        juce::AudioBuffer<float> buf (2, N);
        for (int c = 0; c < 2; ++c) buf.copyFrom (c, 0, sine[(size_t) c].data(), N);

        runLimiter (lim, buf, block);

        const double tp = outputTruePeakDb (buf, sr);
        check (tp <= ceilingDb + 0.2, "hot signal: output true peak <= ceiling");
        check (tp > ceilingDb - 2.0, "hot signal: driven up near the ceiling");
        check (lim.getGainReductionDb() < -1.0f, "hot signal: gain reduction applied");
    }

    // A signal already below the ceiling must pass essentially untouched.
    {
        Limiter lim;
        lim.prepare (sr, 2, block);
        lim.setCeilingDb (ceilingDb);

        auto quiet = makeSine (1000.0, sr, N, 0.1f); // -20 dBFS
        juce::AudioBuffer<float> buf (2, N);
        for (int c = 0; c < 2; ++c) buf.copyFrom (c, 0, quiet[(size_t) c].data(), N);

        runLimiter (lim, buf, block);
        check (lim.getGainReductionDb() > -0.1f, "quiet signal: no limiting");
    }

    // Inter-sample-peak torture: tone at fs/4 phase-shifted so sample peaks sit
    // at -3 dBFS but the true peak is full scale. A true-peak limiter must still
    // hold the OUTPUT true peak at the ceiling.
    {
        Limiter lim;
        lim.prepare (sr, 2, block);
        lim.setCeilingDb (ceilingDb);

        auto isp = makeSine (sr / 4.0, sr, N, 1.0f, 3.14159265358979323846 / 4.0);
        juce::AudioBuffer<float> buf (2, N);
        for (int c = 0; c < 2; ++c) buf.copyFrom (c, 0, isp[(size_t) c].data(), N);

        runLimiter (lim, buf, block);
        const double tp = outputTruePeakDb (buf, sr);
        check (tp <= ceilingDb + 0.3, "inter-sample peaks: output true peak <= ceiling");
    }
}

//==============================================================================
namespace
{
    // Steady-state gain (dB) the biquad applies to a sine at `freq`.
    double biquadGainDb (Biquad& bq, double freq, double sr)
    {
        const int N = (int) sr; // 1 s
        juce::AudioBuffer<float> buf (1, N);
        for (int n = 0; n < N; ++n)
            buf.setSample (0, n, (float) std::sin (2.0 * pi * freq * n / sr));

        auto rmsSecondHalf = [N] (const float* p)
        {
            double s = 0.0; const int h = N / 2;
            for (int n = h; n < N; ++n) s += (double) p[n] * p[n];
            return std::sqrt (s / (N - h));
        };

        std::vector<float> input (buf.getReadPointer (0), buf.getReadPointer (0) + N);
        bq.processBlock (buf, 1);
        const double g = rmsSecondHalf (buf.getReadPointer (0)) / rmsSecondHalf (input.data());
        return 20.0 * std::log10 (g);
    }
}

static void testEq()
{
    std::cout << "[Biquad / EQ]\n";
    const double sr = 48000.0;

    { Biquad bq; bq.setPeak (sr, 1000.0, 1.0, 6.0);
      checkNear (biquadGainDb (bq, 1000.0, sr), 6.0, 0.4, "peak +6 dB @1k applies +6 dB"); }

    { Biquad bq; bq.setPeak (sr, 1000.0, 1.0, 0.0);
      checkNear (biquadGainDb (bq, 1000.0, sr), 0.0, 0.05, "peak 0 dB is transparent"); }

    { Biquad bq; bq.setPeak (sr, 1000.0, 1.0, 6.0);
      check (biquadGainDb (bq, 8000.0, sr) < 1.0, "peak @1k leaves 8k mostly alone"); }

    { Biquad bq; bq.setHighShelf (sr, 6000.0, 0.707, 6.0);
      checkNear (biquadGainDb (bq, 16000.0, sr), 6.0, 0.6, "high shelf +6 dB lifts the top"); }

    { Biquad bq; bq.setHighPass (sr, 1000.0, 0.707);
      check (biquadGainDb (bq, 100.0, sr) < -20.0, "HPF @1k strongly attenuates 100 Hz");
      check (biquadGainDb (bq, 10000.0, sr) > -1.0, "HPF @1k passes 10 kHz"); }
}

static void testCrossover()
{
    std::cout << "[LinkwitzRiley3 crossover]\n";
    const double sr = 48000.0;
    const int N = (int) sr;

    LinkwitzRiley3 xo;
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) N, (juce::uint32) 2 };
    xo.prepare (spec);
    xo.setCrossovers (150.0f, 2500.0f);

    juce::AudioBuffer<float> low (2, N), mid (2, N), high (2, N), sum (2, N);

    auto rmsSecondHalf = [N] (const float* p)
    {
        double s = 0.0; const int h = N / 2;
        for (int n = h; n < N; ++n) s += (double) p[n] * p[n];
        return std::sqrt (s / (N - h));
    };

    for (double f : { 50.0, 150.0, 500.0, 2500.0, 9000.0 })
    {
        juce::AudioBuffer<float> in (2, N);
        for (int c = 0; c < 2; ++c)
            for (int n = 0; n < N; ++n)
                in.setSample (c, n, (float) std::sin (2.0 * pi * f * n / sr));

        xo.reset();
        xo.split (in, low, mid, high, N, 2);

        for (int c = 0; c < 2; ++c)
        {
            sum.copyFrom (c, 0, low,  c, 0, N);
            sum.addFrom  (c, 0, mid,  c, 0, N);
            sum.addFrom  (c, 0, high, c, 0, N);
        }

        const double g = rmsSecondHalf (sum.getReadPointer (0)) / rmsSecondHalf (in.getReadPointer (0));
        checkNear (20.0 * std::log10 (g), 0.0, 0.6,
                   "bands sum flat at " + juce::String ((int) f).toStdString() + " Hz");
    }
}

static void testAssistant()
{
    std::cout << "[Assistant]\n";

    AnalysisResults a;
    a.sampleRate = 48000.0;
    a.hasSpectrum = true;
    a.spectrumDb.assign ((size_t) SpectrumAnalyzer::numBins, -30.0f); // flat source
    a.integratedLufs = -20.0f;
    a.crestFactorDb  = 16.0f; // peaky
    a.widthRatio     = 0.2f;  // narrow

    const auto s = assistant::compute (a, targets::hipHopStreaming);

    checkNear (s.inputGain, 6.0, 0.1, "input gain pushes toward target LUFS (-14 from -20)");
    check (s.lowShelfGain > 0.5f, "flat source -> low shelf boost toward hip-hop curve");
    check (s.highShelfGain < 0.0f, "flat source -> top trimmed (warm, un-hyped)");
    check (s.bandRatio[1] > 1.5f, "peaky source -> multiband compression engaged");
    check (s.bandRatio[0] > s.bandRatio[1], "low band compresses a touch more (808 control)");
    check (s.width > 100.0f, "narrow source -> widened");
    checkNear (s.satDrive, 2.0, 0.01, "applies the target's default saturation");
    checkNear (s.ceiling, -1.0, 0.01, "ceiling held at -1 dBTP");
}

//==============================================================================
int main()
{
    std::cout << "rare-steak test harness\n=======================\n";

    testLoudness();
    testSpectrum();
    testLimiter();
    testEq();
    testCrossover();
    testAssistant();

    std::cout << "=======================\n"
              << (failures == 0 ? "ALL PASSED" : "FAILED")
              << "  (" << (checks - failures) << "/" << checks << " checks)\n";
    return failures == 0 ? 0 : 1;
}
