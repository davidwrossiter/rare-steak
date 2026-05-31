#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <cmath>

//==============================================================================
/** Central registry of parameter IDs and the layout builders that add them to
    the APVTS. Keeping the IDs here (one source of truth) means modules, the UI,
    and the Assistant all refer to the same strings. */
namespace params
{
    inline juce::NormalisableRange<float> freqRange (float lo, float hi)
    {
        juce::NormalisableRange<float> r (lo, hi, 1.0f);
        r.setSkewForCentre (std::sqrt (lo * hi)); // geometric centre => log-like feel
        return r;
    }

    inline juce::NormalisableRange<float> gainRange()
    {
        return { -15.0f, 15.0f, 0.01f };
    }

    // Per-module bypass toggles (false = active). The Assistant leaves these on.
    inline constexpr const char* eqBypass  = "eq_bypass";
    inline constexpr const char* dynBypass = "dyn_bypass";
    inline constexpr const char* satBypass = "sat_bypass";
    inline constexpr const char* imgBypass = "img_bypass";

    inline void addBypass (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                           const char* id, const juce::String& name)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, false));
    }

    // --- Equalizer ----------------------------------------------------------
    inline constexpr const char* eqHpfFreq = "eq_hpf_freq";
    inline constexpr const char* eqHpfOn   = "eq_hpf_on";
    inline constexpr const char* eqLsFreq  = "eq_ls_freq";
    inline constexpr const char* eqLsGain  = "eq_ls_gain";
    inline constexpr const char* eqHsFreq  = "eq_hs_freq";
    inline constexpr const char* eqHsGain  = "eq_hs_gain";

    inline constexpr int numEqBells = 4;
    inline constexpr std::array<const char*, numEqBells> eqBellFreq { "eq_b1_freq", "eq_b2_freq", "eq_b3_freq", "eq_b4_freq" };
    inline constexpr std::array<const char*, numEqBells> eqBellGain { "eq_b1_gain", "eq_b2_gain", "eq_b3_gain", "eq_b4_gain" };
    inline constexpr std::array<const char*, numEqBells> eqBellQ    { "eq_b1_q",    "eq_b2_q",    "eq_b3_q",    "eq_b4_q" };
    inline constexpr std::array<float, numEqBells>       eqBellDefaultFreq { 150.0f, 600.0f, 2200.0f, 7000.0f };

    inline void addEqualizer (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
    {
        using Float = juce::AudioParameterFloat;
        using Bool  = juce::AudioParameterBool;
        auto hz = juce::AudioParameterFloatAttributes().withLabel ("Hz");
        auto db = juce::AudioParameterFloatAttributes().withLabel ("dB");

        addBypass (layout, eqBypass, "EQ Bypass");

        layout.add (std::make_unique<Float> (juce::ParameterID { eqHpfFreq, 1 }, "HPF Freq",
            freqRange (20.0f, 400.0f), 30.0f, hz));
        layout.add (std::make_unique<Bool>  (juce::ParameterID { eqHpfOn, 1 }, "HPF On", false));

        layout.add (std::make_unique<Float> (juce::ParameterID { eqLsFreq, 1 }, "Low Shelf Freq",
            freqRange (40.0f, 400.0f), 100.0f, hz));
        layout.add (std::make_unique<Float> (juce::ParameterID { eqLsGain, 1 }, "Low Shelf Gain",
            gainRange(), 0.0f, db));

        for (int i = 0; i < numEqBells; ++i)
        {
            layout.add (std::make_unique<Float> (juce::ParameterID { eqBellFreq[(size_t) i], 1 },
                "Band " + juce::String (i + 1) + " Freq", freqRange (30.0f, 18000.0f),
                eqBellDefaultFreq[(size_t) i], hz));
            layout.add (std::make_unique<Float> (juce::ParameterID { eqBellGain[(size_t) i], 1 },
                "Band " + juce::String (i + 1) + " Gain", gainRange(), 0.0f, db));
            layout.add (std::make_unique<Float> (juce::ParameterID { eqBellQ[(size_t) i], 1 },
                "Band " + juce::String (i + 1) + " Q",
                [] { auto r = juce::NormalisableRange<float> (0.3f, 6.0f, 0.01f);
                     r.setSkewForCentre (1.0f); return r; }(), 1.0f));
        }

        layout.add (std::make_unique<Float> (juce::ParameterID { eqHsFreq, 1 }, "High Shelf Freq",
            freqRange (2000.0f, 18000.0f), 8000.0f, hz));
        layout.add (std::make_unique<Float> (juce::ParameterID { eqHsGain, 1 }, "High Shelf Gain",
            gainRange(), 0.0f, db));
    }

    // --- Multiband dynamics -------------------------------------------------
    inline constexpr const char* dynXoverLo = "dyn_xover_lo";
    inline constexpr const char* dynXoverHi = "dyn_xover_hi";
    inline constexpr std::array<const char*, 3> dynThresh  { "dyn_lo_thresh",  "dyn_mid_thresh",  "dyn_hi_thresh" };
    inline constexpr std::array<const char*, 3> dynRatio   { "dyn_lo_ratio",   "dyn_mid_ratio",   "dyn_hi_ratio" };
    inline constexpr std::array<const char*, 3> dynAttack  { "dyn_lo_attack",  "dyn_mid_attack",  "dyn_hi_attack" };
    inline constexpr std::array<const char*, 3> dynRelease { "dyn_lo_release", "dyn_mid_release", "dyn_hi_release" };
    inline constexpr std::array<const char*, 3> dynMakeup  { "dyn_lo_makeup",  "dyn_mid_makeup",  "dyn_hi_makeup" };
    inline constexpr std::array<const char*, 3> dynBandName { "Low", "Mid", "High" };

    inline void addDynamics (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
    {
        using Float = juce::AudioParameterFloat;
        auto hz = juce::AudioParameterFloatAttributes().withLabel ("Hz");
        auto db = juce::AudioParameterFloatAttributes().withLabel ("dB");
        auto ms = juce::AudioParameterFloatAttributes().withLabel ("ms");

        addBypass (layout, dynBypass, "Dynamics Bypass");

        layout.add (std::make_unique<Float> (juce::ParameterID { dynXoverLo, 1 }, "Crossover Low",
            freqRange (40.0f, 500.0f), 150.0f, hz));
        layout.add (std::make_unique<Float> (juce::ParameterID { dynXoverHi, 1 }, "Crossover High",
            freqRange (500.0f, 8000.0f), 2500.0f, hz));

        auto msRange = [] { auto r = juce::NormalisableRange<float> (0.5f, 200.0f, 0.1f); r.setSkewForCentre (20.0f); return r; };
        auto relRange = [] { auto r = juce::NormalisableRange<float> (10.0f, 1000.0f, 1.0f); r.setSkewForCentre (150.0f); return r; };

        for (int b = 0; b < 3; ++b)
        {
            const auto name = juce::String (dynBandName[(size_t) b]) + " ";
            layout.add (std::make_unique<Float> (juce::ParameterID { dynThresh[(size_t) b], 1 }, name + "Threshold",
                juce::NormalisableRange<float> { -40.0f, 0.0f, 0.01f }, 0.0f, db));
            layout.add (std::make_unique<Float> (juce::ParameterID { dynRatio[(size_t) b], 1 }, name + "Ratio",
                juce::NormalisableRange<float> { 1.0f, 20.0f, 0.01f, 0.5f }, 1.0f));
            layout.add (std::make_unique<Float> (juce::ParameterID { dynAttack[(size_t) b], 1 }, name + "Attack",
                msRange(), 20.0f, ms));
            layout.add (std::make_unique<Float> (juce::ParameterID { dynRelease[(size_t) b], 1 }, name + "Release",
                relRange(), 150.0f, ms));
            layout.add (std::make_unique<Float> (juce::ParameterID { dynMakeup[(size_t) b], 1 }, name + "Makeup",
                juce::NormalisableRange<float> { 0.0f, 12.0f, 0.01f }, 0.0f, db));
        }
    }

    // --- Saturation ---------------------------------------------------------
    inline constexpr const char* satDrive = "sat_drive";
    inline constexpr const char* satMix   = "sat_mix";

    inline void addSaturation (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
    {
        using Float = juce::AudioParameterFloat;
        addBypass (layout, satBypass, "Saturation Bypass");
        layout.add (std::make_unique<Float> (juce::ParameterID { satDrive, 1 }, "Sat Drive",
            juce::NormalisableRange<float> { 0.0f, 24.0f, 0.01f }, 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));
        layout.add (std::make_unique<Float> (juce::ParameterID { satMix, 1 }, "Sat Mix",
            juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 100.0f,
            juce::AudioParameterFloatAttributes().withLabel ("%")));
    }

    // --- Imager -------------------------------------------------------------
    inline constexpr const char* imgWidth    = "img_width";
    inline constexpr const char* imgMonoFreq = "img_mono_freq";

    inline void addImager (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
    {
        using Float = juce::AudioParameterFloat;
        addBypass (layout, imgBypass, "Imager Bypass");
        layout.add (std::make_unique<Float> (juce::ParameterID { imgWidth, 1 }, "Width",
            juce::NormalisableRange<float> { 0.0f, 200.0f, 0.1f }, 100.0f,
            juce::AudioParameterFloatAttributes().withLabel ("%")));
        layout.add (std::make_unique<Float> (juce::ParameterID { imgMonoFreq, 1 }, "Mono Below",
            juce::NormalisableRange<float> { 0.0f, 300.0f, 1.0f }, 120.0f,
            juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    }

    // --- Maximizer ----------------------------------------------------------
    inline constexpr const char* maxInputGain = "max_input_gain";
    inline constexpr const char* maxCeiling   = "max_ceiling";
    inline constexpr const char* maxRelease   = "max_release";
    inline constexpr const char* maxClipDrive = "max_clip_drive";

    inline void addMaximizer (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
    {
        using Float = juce::AudioParameterFloat;
        using Range = juce::NormalisableRange<float>;

        layout.add (std::make_unique<Float> (
            juce::ParameterID { maxInputGain, 1 }, "Input Gain",
            Range { -12.0f, 24.0f, 0.01f }, 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));

        layout.add (std::make_unique<Float> (
            juce::ParameterID { maxCeiling, 1 }, "Ceiling",
            Range { -6.0f, 0.0f, 0.01f }, -1.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dBTP")));

        layout.add (std::make_unique<Float> (
            juce::ParameterID { maxRelease, 1 }, "Release",
            Range { 1.0f, 1000.0f, 0.1f, 0.4f }, 100.0f,
            juce::AudioParameterFloatAttributes().withLabel ("ms")));

        layout.add (std::make_unique<Float> (
            juce::ParameterID { maxClipDrive, 1 }, "Clip Drive",
            Range { 0.0f, 12.0f, 0.01f }, 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));
    }

    //=========================================================================
    inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        addEqualizer (layout);
        addDynamics (layout);
        addSaturation (layout);
        addImager (layout);
        addMaximizer (layout);
        return layout;
    }
}
