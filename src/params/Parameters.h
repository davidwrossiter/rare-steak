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
        addMaximizer (layout);
        return layout;
    }
}
