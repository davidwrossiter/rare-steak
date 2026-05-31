#include "PluginEditor.h"

#include <cmath>

namespace
{
    const juce::Colour kBackground { 0xff14110f };
    const juce::Colour kAccent     { 0xffd14b28 };
    const juce::Colour kPanel      { 0xff1e1a17 };
    const juce::Colour kGrid       { 0x22ffffff };

    constexpr float kDisplayRangeDb = 72.0f; // top-to-bottom span of the spectrum view
}

//==============================================================================
RareSteakAudioProcessorEditor::RareSteakAudioProcessorEditor (RareSteakAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    latest.spectrumDb.assign ((size_t) SpectrumAnalyzer::numBins, -120.0f);
    setSize (720, 480);
    startTimerHz (30);
}

RareSteakAudioProcessorEditor::~RareSteakAudioProcessorEditor()
{
    stopTimer();
}

void RareSteakAudioProcessorEditor::timerCallback()
{
    latest = processorRef.getAnalyzer().getResults();
    repaint();
}

//==============================================================================
void RareSteakAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBackground);

    auto bounds = getLocalBounds().reduced (16);

    // Header
    auto header = bounds.removeFromTop (40);
    g.setColour (kAccent);
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.drawText ("rare-steak", header, juce::Justification::topLeft);
    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("metering", header, juce::Justification::topRight);

    bounds.removeFromTop (8);

    auto meterArea = bounds.removeFromBottom (70);
    bounds.removeFromBottom (10);

    drawSpectrum (g, bounds.toFloat());
    drawMeters   (g, meterArea.toFloat());
}

void RareSteakAudioProcessorEditor::drawSpectrum (juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour (kPanel);
    g.fillRoundedRectangle (area, 4.0f);

    const double sr = latest.sampleRate > 0.0 ? latest.sampleRate : 48000.0;

    auto freqToX = [area] (double f)
    {
        const double lo = std::log10 (20.0), hi = std::log10 (20000.0);
        const double t = (std::log10 (juce::jlimit (20.0, 20000.0, f)) - lo) / (hi - lo);
        return area.getX() + (float) t * area.getWidth();
    };

    // Frequency grid
    g.setFont (juce::FontOptions (10.0f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = freqToX (f);
        g.setColour (kGrid);
        g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.drawText (f >= 1000.0 ? juce::String (f / 1000.0, 0) + "k" : juce::String (f, 0),
                    (int) x + 2, (int) area.getBottom() - 14, 30, 12, juce::Justification::left);
    }

    if (! latest.hasSpectrum)
        return;

    // Normalise to the peak so the curve shows tonal *shape* regardless of level.
    float maxDb = -200.0f;
    for (float v : latest.spectrumDb) maxDb = juce::jmax (maxDb, v);

    auto dbToY = [area] (float normDb)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (normDb + kDisplayRangeDb) / kDisplayRangeDb);
        return area.getBottom() - t * area.getHeight();
    };

    juce::Path curve;
    bool started = false;
    float lastX = -1.0e9f;
    for (int b = 1; b < (int) latest.spectrumDb.size(); ++b)
    {
        const double f = SpectrumAnalyzer::binToFrequency (b, sr);
        if (f < 20.0) continue;
        if (f > 20000.0) break;

        const float x = freqToX (f);
        if (x - lastX < 1.0f && started) continue; // light decimation
        lastX = x;

        const float y = dbToY (latest.spectrumDb[(size_t) b] - maxDb);
        if (! started) { curve.startNewSubPath (x, y); started = true; }
        else            curve.lineTo (x, y);
    }

    g.setColour (kAccent.withAlpha (0.9f));
    g.strokePath (curve, juce::PathStrokeType (1.6f));
}

void RareSteakAudioProcessorEditor::drawMeters (juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour (kPanel);
    g.fillRoundedRectangle (area, 4.0f);
    area = area.reduced (12.0f, 8.0f);

    struct Item { const char* label; juce::String value; };
    const Item items[] = {
        { "MOMENTARY", formatLufs (latest.momentaryLufs)  + " LUFS" },
        { "SHORT-TERM",formatLufs (latest.shortTermLufs)  + " LUFS" },
        { "INTEGRATED",formatLufs (latest.integratedLufs) + " LUFS" },
        { "TRUE PEAK", (latest.truePeakDb <= -120.0f ? juce::String ("--")
                                                     : juce::String (latest.truePeakDb, 1)) + " dBTP" }
    };

    const int n = (int) std::size (items);
    const float colW = area.getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        auto col = area.withX (area.getX() + (float) i * colW).withWidth (colW);
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (items[(size_t) i].label, col.removeFromTop (16.0f), juce::Justification::centredLeft);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
        g.drawText (items[(size_t) i].value, col, juce::Justification::centredLeft);
    }
}

juce::String RareSteakAudioProcessorEditor::formatLufs (float v)
{
    return v <= LoudnessMeter::silenceLufs + 0.5f ? juce::String ("--") : juce::String (v, 1);
}

void RareSteakAudioProcessorEditor::resized() {}
