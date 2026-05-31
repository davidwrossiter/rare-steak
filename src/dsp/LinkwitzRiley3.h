#pragma once

#include <juce_dsp/juce_dsp.h>

//==============================================================================
/** A 3-way Linkwitz-Riley crossover that reconstructs flat.

    Splitting twice naively misaligns the low band's phase against mid+high, so
    the bands wouldn't sum flat. The fix is the standard one: pass the low band
    through an allpass at the upper crossover, matching the phase the mid/high
    split imposes. low + mid + high then has a flat magnitude response.

        low  = AP(fHi) . LP(fLo)
        mid  = LP(fHi) . HP(fLo)
        high = HP(fHi) . HP(fLo)
*/
class LinkwitzRiley3
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        using T = juce::dsp::LinkwitzRileyFilterType;
        lpLo.prepare (spec); lpLo.setType (T::lowpass);
        hpLo.prepare (spec); hpLo.setType (T::highpass);
        apHi.prepare (spec); apHi.setType (T::allpass);
        lpHi.prepare (spec); lpHi.setType (T::lowpass);
        hpHi.prepare (spec); hpHi.setType (T::highpass);
    }

    void setCrossovers (float fLo, float fHi)
    {
        lpLo.setCutoffFrequency (fLo);
        hpLo.setCutoffFrequency (fLo);
        apHi.setCutoffFrequency (fHi);
        lpHi.setCutoffFrequency (fHi);
        hpHi.setCutoffFrequency (fHi);
    }

    void reset()
    {
        lpLo.reset(); hpLo.reset(); apHi.reset(); lpHi.reset(); hpHi.reset();
    }

    /** Splits `in` (first `ch` channels, `n` samples) into the three band buffers. */
    void split (const juce::AudioBuffer<float>& in,
                juce::AudioBuffer<float>& low,
                juce::AudioBuffer<float>& mid,
                juce::AudioBuffer<float>& high,
                int n, int ch)
    {
        for (int c = 0; c < ch; ++c)
        {
            low.copyFrom (c, 0, in, c, 0, n);
            mid.copyFrom (c, 0, in, c, 0, n);
        }

        process (lpLo, low, n, ch);   // low  = LP(fLo)
        process (hpLo, mid, n, ch);   // mid  = HP(fLo)

        for (int c = 0; c < ch; ++c)
            high.copyFrom (c, 0, mid, c, 0, n);

        process (apHi, low,  n, ch);  // align low to the upper split
        process (lpHi, mid,  n, ch);  // mid  band
        process (hpHi, high, n, ch);  // high band
    }

private:
    static void process (juce::dsp::LinkwitzRileyFilter<float>& f,
                         juce::AudioBuffer<float>& b, int n, int ch)
    {
        auto block = juce::dsp::AudioBlock<float> (b)
                         .getSubsetChannelBlock (0, (size_t) ch)
                         .getSubBlock (0, (size_t) n);
        f.process (juce::dsp::ProcessContextReplacing<float> (block));
    }

    juce::dsp::LinkwitzRileyFilter<float> lpLo, hpLo, apHi, lpHi, hpHi;
};
