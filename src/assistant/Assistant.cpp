#include "Assistant.h"

#include "../params/Parameters.h"

#include <cmath>

namespace assistant
{

AssistantSettings compute (const AnalysisResults& analysis, const TargetProfile& target)
{
    AssistantSettings s;

    // ---- Tonal match -------------------------------------------------------
    // Measured level (dB) averaged over ~1/3 octave around f.
    auto measuredDbAt = [&analysis] (float f) -> float
    {
        if (! analysis.hasSpectrum || analysis.sampleRate <= 0.0)
            return 0.0f;

        const double sr = analysis.sampleRate;
        const int numBins = (int) analysis.spectrumDb.size();
        const int fftSize = numBins * 2;

        int bLo = (int) std::round ((double) (f / 1.122f) * fftSize / sr);
        int bHi = (int) std::round ((double) (f * 1.122f) * fftSize / sr);
        bLo = juce::jlimit (1, numBins - 1, bLo);
        bHi = juce::jlimit (1, numBins - 1, bHi);
        if (bHi < bLo) bHi = bLo;

        double sum = 0.0;
        for (int b = bLo; b <= bHi; ++b)
            sum += analysis.spectrumDb[(size_t) b];
        return (float) (sum / (bHi - bLo + 1));
    };

    // Normalise the measured curve to ~1 kHz so we match shape, not absolute level,
    // then the correction is (target - measured), gently clamped.
    const float measuredRef = measuredDbAt (1000.0f);
    auto correction = [&] (float f)
    {
        const float measuredRel = measuredDbAt (f) - measuredRef;
        return juce::jlimit (-4.0f, 4.0f, target.targetDbAt (f) - measuredRel);
    };

    s.lowShelfGain  = correction (70.0f);
    for (int i = 0; i < params::numEqBells; ++i)
        s.bellGain[(size_t) i] = correction (params::eqBellDefaultFreq[(size_t) i]);
    s.highShelfGain = correction (11000.0f);

    s.hpfOn = true;
    s.hpfFreq = 28.0f; // clear subsonic rumble without touching the 808

    // ---- Loudness ----------------------------------------------------------
    float measuredLufs = analysis.integratedLufs;
    if (measuredLufs <= LoudnessMeter::silenceLufs + 1.0f)
        measuredLufs = -23.0f; // nothing measured: assume a quiet mix

    s.inputGain = juce::jlimit (-6.0f, 18.0f, target.targetLufs - measuredLufs);
    s.ceiling = -1.0f;

    // ---- Dynamics (from crest factor) --------------------------------------
    // Only compress if the material is peakier than the target; more peak => more.
    const float amount = juce::jlimit (0.0f, 1.0f, (analysis.crestFactorDb - target.targetCrestDb) / 8.0f);
    const float ratio  = 1.0f + amount * 2.0f;     // 1:1 .. 3:1
    const float thresh = -6.0f - amount * 6.0f;    // -6 .. -12 dB
    for (int b = 0; b < 3; ++b)
    {
        s.bandRatio[(size_t) b]     = ratio;
        s.bandThreshold[(size_t) b] = thresh;
    }
    // Low band a touch firmer for 808/sub control.
    s.bandRatio[0]     += 0.5f;
    s.bandThreshold[0] -= 2.0f;

    // ---- Width -------------------------------------------------------------
    if (analysis.widthRatio > 1.0e-4f)
        s.width = juce::jlimit (80.0f, 130.0f,
                                100.0f * std::sqrt (target.targetWidthRatio / analysis.widthRatio));
    else
        s.width = 100.0f;
    s.monoFreq = 120.0f;

    // ---- Character ---------------------------------------------------------
    s.satDrive = target.defaultSatDrive;
    s.satMix = 100.0f;

    return s;
}

void apply (const AssistantSettings& s, juce::AudioProcessorValueTreeState& apvts)
{
    auto set = [&apvts] (const char* id, float value)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    };

    set (params::eqHpfOn,   s.hpfOn ? 1.0f : 0.0f);
    set (params::eqHpfFreq, s.hpfFreq);
    set (params::eqLsGain,  s.lowShelfGain);
    set (params::eqHsGain,  s.highShelfGain);
    for (int i = 0; i < params::numEqBells; ++i)
        set (params::eqBellGain[(size_t) i], s.bellGain[(size_t) i]);

    for (int b = 0; b < 3; ++b)
    {
        set (params::dynThresh[(size_t) b], s.bandThreshold[(size_t) b]);
        set (params::dynRatio[(size_t) b],  s.bandRatio[(size_t) b]);
    }

    set (params::satDrive, s.satDrive);
    set (params::satMix,   s.satMix);

    set (params::imgWidth,    s.width);
    set (params::imgMonoFreq, s.monoFreq);

    set (params::maxInputGain, s.inputGain);
    set (params::maxCeiling,   s.ceiling);
}

} // namespace assistant
