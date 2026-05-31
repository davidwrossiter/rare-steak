#include "PluginEditor.h"

#include "params/Parameters.h"
#include "assistant/Assistant.h"
#include "assistant/TargetProfile.h"
#include "assistant/ReferenceAnalyzer.h"

#include <cmath>

namespace
{
    const juce::Colour kBackground { 0xff14110f };
    const juce::Colour kAccent     { 0xffd14b28 };
    const juce::Colour kPanel      { 0xff1e1a17 };
    const juce::Colour kGrid       { 0x22ffffff };

    constexpr int   kHeaderH = 44, kStatusH = 18, kToolbarH = 30, kMetersHeight = 70, kControlsHeight = 116;
}

//==============================================================================
RareSteakAudioProcessorEditor::RareSteakAudioProcessorEditor (RareSteakAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    latest.spectrumDb.assign ((size_t) SpectrumAnalyzer::numBins, -120.0f);

    targetBox.addItem ("Streaming  -14 LUFS", 1);
    targetBox.addItem ("Loud  -8 LUFS", 2);
    targetBox.addItem ("Reference (load a file)", referenceItemId);
    targetBox.setItemEnabled (referenceItemId, false);
    targetBox.setSelectedId (1, juce::dontSendNotification);
    targetBox.setColour (juce::ComboBox::backgroundColourId, kPanel);
    addAndMakeVisible (targetBox);

    masterButton.setColour (juce::TextButton::buttonColourId, kAccent);
    masterButton.onClick = [this] { startCapture(); };
    addAndMakeVisible (masterButton);

    for (auto* b : { &loadRefButton, &savePresetButton, &loadPresetButton })
    {
        b->setColour (juce::TextButton::buttonColourId, kPanel);
        addAndMakeVisible (*b);
    }
    loadRefButton.onClick    = [this] { loadReference(); };
    savePresetButton.onClick = [this] { savePreset(); };
    loadPresetButton.onClick = [this] { loadPreset(); };

    statusLabel.setText ("Ready - play your loudest section, then hit MASTER",
                         juce::dontSendNotification);
    statusLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
    statusLabel.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (statusLabel);

    setupBypass (eqBypassBtn,  params::eqBypass,  eqBypassAtt);
    setupBypass (dynBypassBtn, params::dynBypass, dynBypassAtt);
    setupBypass (satBypassBtn, params::satBypass, satBypassAtt);
    setupBypass (imgBypassBtn, params::imgBypass, imgBypassAtt);

    setupKnob (inputGainKnob, inputGainLabel, "INPUT GAIN", params::maxInputGain, inputGainAtt);
    setupKnob (ceilingKnob,   ceilingLabel,   "CEILING",    params::maxCeiling,   ceilingAtt);
    setupKnob (clipDriveKnob, clipDriveLabel, "CLIP DRIVE", params::maxClipDrive, clipDriveAtt);

    setSize (720, 640);
    startTimerHz (timerHz);
}

RareSteakAudioProcessorEditor::~RareSteakAudioProcessorEditor()
{
    stopTimer();
}

void RareSteakAudioProcessorEditor::setupKnob (juce::Slider& s, juce::Label& l,
                                               const juce::String& name, const char* paramID,
                                               std::unique_ptr<SliderAttachment>& att)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 18);
    s.setColour (juce::Slider::rotarySliderFillColourId, kAccent);
    s.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colours::white.withAlpha (0.15f));
    s.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (s);

    l.setText (name, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.5f));
    l.setFont (juce::FontOptions (11.0f));
    addAndMakeVisible (l);

    att = std::make_unique<SliderAttachment> (processorRef.getValueTreeState(), paramID, s);
}

void RareSteakAudioProcessorEditor::setupBypass (juce::TextButton& b, const char* paramID,
                                                 std::unique_ptr<ButtonAttachment>& att)
{
    b.setClickingTogglesState (true);
    b.setColour (juce::TextButton::buttonColourId,   kAccent);                 // active (lit)
    b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff3a3430)); // bypassed (dim)
    b.setColour (juce::TextButton::textColourOffId,  juce::Colours::black);
    b.setColour (juce::TextButton::textColourOnId,   juce::Colours::white.withAlpha (0.5f));
    addAndMakeVisible (b);
    att = std::make_unique<ButtonAttachment> (processorRef.getValueTreeState(), paramID, b);
}

const TargetProfile& RareSteakAudioProcessorEditor::currentTargetProfile() const
{
    const int sel = targetBox.getSelectedId();
    if (sel == referenceItemId && hasReference) return referenceProfile;
    if (sel == 2)                               return targets::hipHopLoud;
    return targets::hipHopStreaming;
}

//==============================================================================
void RareSteakAudioProcessorEditor::startCapture()
{
    if (capturing)
        return;

    capturing = true;
    captureFramesRemaining = (int) (captureSeconds * timerHz);
    processorRef.getAnalyzer().resetMeasurement();
    processorRef.setCaptureInput (true);
    masterButton.setEnabled (false);
    statusLabel.setText ("Listening to the source...", juce::dontSendNotification);
}

void RareSteakAudioProcessorEditor::finishCapture()
{
    const auto results = processorRef.getAnalyzer().getResults();

    const int sel = targetBox.getSelectedId();
    const TargetProfile* profile = &targets::hipHopStreaming;
    if (sel == referenceItemId && hasReference) profile = &referenceProfile;
    else if (sel == 2)                          profile = &targets::hipHopLoud;

    const auto settings = assistant::compute (results, *profile);
    assistant::apply (settings, processorRef.getValueTreeState());

    processorRef.setCaptureInput (false);
    capturing = false;
    masterButton.setEnabled (true);
    statusLabel.setText (juce::String ("Mastered toward ") + profile->name
                             + " - refine the chain to taste",
                         juce::dontSendNotification);
}

void RareSteakAudioProcessorEditor::loadReference()
{
    chooser = std::make_unique<juce::FileChooser> (
        "Load a reference track", juce::File{}, "*.wav;*.aiff;*.aif;*.flac;*.ogg");

    const auto flags = juce::FileBrowserComponent::openMode
                     | juce::FileBrowserComponent::canSelectFiles;

    chooser->launchAsync (flags, [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (! file.existsAsFile())
            return;

        TargetProfile p;
        if (reference::analyzeFile (file, p))
        {
            referenceProfile = p;
            hasReference = true;
            targetBox.changeItemText (referenceItemId, "Reference: " + file.getFileNameWithoutExtension());
            targetBox.setItemEnabled (referenceItemId, true);
            targetBox.setSelectedId (referenceItemId, juce::dontSendNotification);
            statusLabel.setText ("Reference analysed - hit MASTER to match it", juce::dontSendNotification);
        }
        else
        {
            statusLabel.setText ("Could not read that audio file", juce::dontSendNotification);
        }
    });
}

void RareSteakAudioProcessorEditor::savePreset()
{
    chooser = std::make_unique<juce::FileChooser> (
        "Save preset", juce::File{}, "*.xml");

    const auto flags = juce::FileBrowserComponent::saveMode
                     | juce::FileBrowserComponent::canSelectFiles
                     | juce::FileBrowserComponent::warnAboutOverwriting;

    chooser->launchAsync (flags, [this] (const juce::FileChooser& fc)
    {
        auto file = fc.getResult();
        if (file == juce::File{})
            return;

        file = file.withFileExtension ("xml");
        if (auto xml = processorRef.getValueTreeState().copyState().createXml())
            xml->writeTo (file);
        statusLabel.setText ("Saved preset: " + file.getFileName(), juce::dontSendNotification);
    });
}

void RareSteakAudioProcessorEditor::loadPreset()
{
    chooser = std::make_unique<juce::FileChooser> (
        "Load preset", juce::File{}, "*.xml");

    const auto flags = juce::FileBrowserComponent::openMode
                     | juce::FileBrowserComponent::canSelectFiles;

    chooser->launchAsync (flags, [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (! file.existsAsFile())
            return;

        if (auto xml = juce::XmlDocument::parse (file))
        {
            processorRef.getValueTreeState().replaceState (juce::ValueTree::fromXml (*xml));
            statusLabel.setText ("Loaded preset: " + file.getFileName(), juce::dontSendNotification);
        }
        else
        {
            statusLabel.setText ("Could not read that preset", juce::dontSendNotification);
        }
    });
}

void RareSteakAudioProcessorEditor::timerCallback()
{
    latest = processorRef.getAnalyzer().getResults();

    if (capturing)
    {
        if (--captureFramesRemaining <= 0)
        {
            finishCapture();
        }
        else
        {
            const int secs = (int) std::ceil (captureFramesRemaining / (double) timerHz);
            statusLabel.setText ("Listening to the source... " + juce::String (secs) + "s",
                                 juce::dontSendNotification);
        }
    }

    repaint();
}

//==============================================================================
RareSteakAudioProcessorEditor::Layout RareSteakAudioProcessorEditor::computeLayout() const
{
    auto b = getLocalBounds().reduced (16);
    Layout L;
    L.header = b.removeFromTop (kHeaderH);
    b.removeFromTop (4);
    L.status = b.removeFromTop (kStatusH);
    b.removeFromTop (6);
    L.toolbar = b.removeFromTop (kToolbarH);
    b.removeFromTop (10);
    L.controls = b.removeFromBottom (kControlsHeight);
    b.removeFromBottom (10);
    L.meters = b.removeFromBottom (kMetersHeight);
    b.removeFromBottom (10);
    L.spectrum = b;
    return L;
}

void RareSteakAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBackground);
    const auto L = computeLayout();

    g.setColour (kAccent);
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.drawText ("rare-steak", L.header, juce::Justification::centredLeft);

    drawSpectrum (g, L.spectrum.toFloat());
    drawMeters   (g, L.meters.toFloat());

    g.setColour (kPanel);
    g.fillRoundedRectangle (L.controls.toFloat(), 4.0f);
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

    // Align everything to ~1 kHz so the view compares tonal *shape*, not level.
    constexpr float displayTop = 18.0f, displayBottom = -54.0f;
    auto dbToY = [area] (float relDb)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (relDb - displayBottom) / (displayTop - displayBottom));
        return area.getBottom() - t * area.getHeight();
    };

    // 0 dB (1 kHz reference) line.
    g.setColour (kGrid);
    g.drawHorizontalLine ((int) dbToY (0.0f), area.getX(), area.getRight());

    // Faint target tonal-balance overlay — what MASTER aims for.
    {
        const auto& profile = currentTargetProfile();
        juce::Path target;
        bool startedT = false;
        for (double f = 20.0; f <= 20000.0; f *= 1.04)
        {
            const float x = freqToX (f);
            const float y = dbToY (profile.targetDbAt ((float) f));
            if (! startedT) { target.startNewSubPath (x, y); startedT = true; }
            else             target.lineTo (x, y);
        }
        g.setColour (juce::Colours::white.withAlpha (0.30f));
        g.strokePath (target, juce::PathStrokeType (1.4f));
    }

    if (! latest.hasSpectrum)
        return;

    const int numBins = (int) latest.spectrumDb.size();
    const int fftSize = numBins * 2;
    auto binDbAvg = [&] (float fLo, float fHi)
    {
        int bLo = juce::jlimit (1, numBins - 1, (int) std::round ((double) fLo * fftSize / sr));
        int bHi = juce::jlimit (1, numBins - 1, (int) std::round ((double) fHi * fftSize / sr));
        if (bHi < bLo) bHi = bLo;
        double s = 0.0;
        for (int b = bLo; b <= bHi; ++b) s += latest.spectrumDb[(size_t) b];
        return (float) (s / (bHi - bLo + 1));
    };
    const float measuredRef = binDbAvg (900.0f, 1100.0f);

    juce::Path curve;
    bool started = false;
    float lastX = -1.0e9f;
    for (int b = 1; b < numBins; ++b)
    {
        const double f = SpectrumAnalyzer::binToFrequency (b, sr);
        if (f < 20.0) continue;
        if (f > 20000.0) break;

        const float x = freqToX (f);
        if (started && x - lastX < 1.0f) continue;
        lastX = x;

        const float y = dbToY (latest.spectrumDb[(size_t) b] - measuredRef);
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

    const float gr = processorRef.getMaximizer().getGainReductionDb();

    struct Item { const char* label; juce::String value; };
    const Item items[] = {
        { "MOMENTARY",  formatLufs (latest.momentaryLufs)  + " LUFS" },
        { "SHORT-TERM", formatLufs (latest.shortTermLufs)  + " LUFS" },
        { "INTEGRATED", formatLufs (latest.integratedLufs) + " LUFS" },
        { "TRUE PEAK",  (latest.truePeakDb <= -120.0f ? juce::String ("--")
                                                      : juce::String (latest.truePeakDb, 1)) + " dBTP" },
        { "GAIN RED.",  juce::String (gr, 1) + " dB" }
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
        g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
        g.drawText (items[(size_t) i].value, col, juce::Justification::centredLeft);
    }
}

juce::String RareSteakAudioProcessorEditor::formatLufs (float v)
{
    return v <= LoudnessMeter::silenceLufs + 0.5f ? juce::String ("--") : juce::String (v, 1);
}

void RareSteakAudioProcessorEditor::resized()
{
    const auto L = computeLayout();

    auto header = L.header;
    masterButton.setBounds (header.removeFromRight (110).reduced (0, 6));
    header.removeFromRight (8);
    targetBox.setBounds (header.removeFromRight (180).reduced (0, 8));

    statusLabel.setBounds (L.status);

    auto tb = L.toolbar;
    loadPresetButton.setBounds (tb.removeFromRight (66).reduced (0, 2));
    tb.removeFromRight (6);
    savePresetButton.setBounds (tb.removeFromRight (66).reduced (0, 2));
    tb.removeFromRight (6);
    loadRefButton.setBounds (tb.removeFromRight (96).reduced (0, 2));

    for (auto* b : { &eqBypassBtn, &dynBypassBtn, &satBypassBtn, &imgBypassBtn })
    {
        b->setBounds (tb.removeFromLeft (48).reduced (0, 2));
        tb.removeFromLeft (4);
    }

    auto controls = L.controls.reduced (8);
    const int knobW = controls.getWidth() / 3;
    auto place = [] (juce::Slider& s, juce::Label& l, juce::Rectangle<int> r)
    {
        l.setBounds (r.removeFromTop (16));
        s.setBounds (r);
    };
    place (inputGainKnob, inputGainLabel, controls.removeFromLeft (knobW).reduced (8));
    place (ceilingKnob,   ceilingLabel,   controls.removeFromLeft (knobW).reduced (8));
    place (clipDriveKnob, clipDriveLabel, controls.removeFromLeft (knobW).reduced (8));
}
