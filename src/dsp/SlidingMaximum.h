#pragma once

#include <juce_core/juce_core.h>
#include <vector>

//==============================================================================
/** Sliding-window maximum over a fixed window, O(1) amortised per sample and
    allocation-free in process() (a monotonic-decreasing deque on a ring).

    This is what gives a look-ahead limiter its look-ahead: pushing each sample
    returns the maximum over the trailing `window` samples, so the gain computer
    "sees" a peak the moment it enters the window — `window` samples before the
    correspondingly delayed sample is output.
*/
class SlidingMaximum
{
public:
    void prepare (int windowLength)
    {
        window = juce::jmax (1, windowLength);
        const auto cap = (size_t) (window + 1);
        value.assign (cap, 0.0f);
        index.assign (cap, (juce::int64) 0);
        reset();
    }

    void reset()
    {
        head = tail = count = 0;
        n = 0;
    }

    /** Push the next sample; returns the max over the last `window` samples
        (including this one). */
    float process (float x) noexcept
    {
        const int cap = (int) value.size();

        // Drop everything at the back that this sample dominates.
        while (count > 0)
        {
            const int back = (tail - 1 + cap) % cap;
            if (value[(size_t) back] <= x) { tail = back; --count; }
            else break;
        }

        value[(size_t) tail] = x;
        index[(size_t) tail] = n;
        tail = (tail + 1) % cap;
        ++count;

        // Drop the front if it has fallen out of the window.
        const juce::int64 oldest = n - window + 1;
        while (count > 0 && index[(size_t) head] < oldest)
        {
            head = (head + 1) % cap;
            --count;
        }

        ++n;
        return value[(size_t) head];
    }

private:
    std::vector<float> value;
    std::vector<juce::int64> index;
    int window = 1, head = 0, tail = 0, count = 0;
    juce::int64 n = 0;
};
