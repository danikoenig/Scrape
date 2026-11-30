#include "PluginEditor.h"
#include "Colours.h"
#include <cmath>

using namespace ShooterColours;

namespace
{
    constexpr int windowW = 1280, windowH = 720;
    constexpr int margin = 14;
    constexpr int headerH = 44;
    constexpr int rightW = 458;
    const juce::Colour recRed { 0xffff4d5e };

    juce::String formatTime (double s)
    {
        const int m = (int) (s / 60.0);
        return juce::String (m).paddedLeft ('0', 2) + ":" + juce::String (s - m * 60.0, 1).paddedLeft ('0', 4);
    }
}

//==============================================================================
void RecButton::paintButton (juce::Graphics& g, bool over, bool)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const bool on = getToggleState();
    g.setColour (on ? recRed.withAlpha (0.22f) : inset);
    g.fillEllipse (r);
    g.setColour (on ? recRed : (over ? ShooterColours::text : cardBorder.brighter (0.35f)));
    g.drawEllipse (r, 2.5f);
    g.setColour (recRed);
    if (on)
        g.fillRoundedRectangle (juce::Rectangle<float> (24.0f, 24.0f).withCentre (r.getCentre()), 5.0f);
    else
        g.fillEllipse (juce::Rectangle<float> (30.0f, 30.0f).withCentre (r.getCentre()));
}

void LevelBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (inset);
    g.fillRoundedRectangle (r, 3.0f);
    const float db = juce::Decibels::gainToDecibels (value, -60.0f);
    const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    auto fill = r.withWidth (r.getWidth() * frac);
    g.setGradientFill (juce::ColourGradient (accent2, r.getX(), 0.0f, value > 0.98f ? recRed : accent, r.getRight(), 0.0f, false));
    g.fillRoundedRectangle (fill, 3.0f);
}

void RootPill::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const bool hover = isMouseOver();
    g.setColour (hover ? cardBorder : inset);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (cardBorder.brighter (hover ? 0.3f : 0.0f));
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    auto t = getLocalBounds().reduced (10, 0);
    g.setColour (textDim);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText ("ROOT", t.removeFromLeft (34), juce::Justification::centredLeft);
    g.setColour (dim ? textDim : accent2);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText (noteText, t.removeFromLeft (38), juce::Justification::centredLeft);
    g.setColour (textDim);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText (modeText, t, juce::Justification::centredRight);
}

void DragPill::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool ready = processor.hasSample();
    const bool hover = isMouseOver();
    g.setColour (ready ? accent.withAlpha (hover ? 0.28f : 0.16f) : inset);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (ready ? accent : cardBorder);
    g.drawRoundedRectangle (r, 6.0f, 1.2f);

    // Griff aus 2 x 3 Punkten
    g.setColour (ready ? accent2 : textDim.withAlpha (0.5f));
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 2; ++j)
            g.fillEllipse (r.getX() + 14.0f + (float) j * 6.0f, r.getCentreY() - 8.0f + (float) i * 7.0f, 3.2f, 3.2f);

    g.setColour (ready ? text : textDim);
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawText ("DRAG SAMPLE  (WAV)", r.withTrimmedLeft (36.0f), juce::Justification::centredLeft);
}

void DragPill::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || e.getDistanceFromDragStart() < 6 || ! processor.hasSample())
        return;
    dragStarted = true;

    const auto file = processor.exportTrimmed();
    if (file.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles (juce::StringArray (file.getFullPathName()), false, this, nullptr);
}

void DragPill::mouseUp (const juce::MouseEvent& e)
{
    // Klick ohne Ziehen: Datei schreiben und im Finder zeigen
    if (! dragStarted && e.mouseWasClicked() && processor.hasSample())
    {
        const auto file = processor.exportTrimmed();
        if (file.existsAsFile())
            file.revealToUser();
    }
    dragStarted = false;
}

//==============================================================================
ScrapeEditor::ScrapeEditor (ScrapeProcessor& p)
    : AudioProcessorEditor (&p), processor (p), browser (p), waveform (p), dragPill (p)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (browser);
    addAndMakeVisible (waveform);
    waveform.onTrimChanged = [this] { processor.redetectRoot(); };

    // Aufnahme
    recButton.setClickingTogglesState (false);
    recButton.setTooltip ("Record the sound of the page. Press again to stop: the take lands in the editor below.");
    recButton.onClick = [this]
    {
        if (processor.isRecording()) processor.stopRecording();
        else                         processor.startRecording();
    };
    addAndMakeVisible (recButton);

    timeLabel.setFont (juce::FontOptions (28.0f, juce::Font::bold));
    timeLabel.setColour (juce::Label::textColourId, text);
    timeLabel.setJustificationType (juce::Justification::centredLeft);
    timeLabel.setText ("00:00.0", juce::dontSendNotification);
    addAndMakeVisible (timeLabel);

    statusLabel.setFont (juce::FontOptions (11.0f));
    statusLabel.setColour (juce::Label::textColourId, textDim);
    statusLabel.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (statusLabel);
    addAndMakeVisible (levelBar);

    sourceButton.setTooltip ("Where the sound comes from. TAP: the page's sound from the system (macOS 14.2+). "
                             "PAGE: inside the web page. INPUT: an audio input, e.g. a loopback channel pair.");
    sourceButton.onClick = [this] { if (! processor.isRecording()) showSourceMenu(); };
    addAndMakeVisible (sourceButton);

    clearButton.setTooltip ("Remove the sample and start over. The recorded WAV stays in ~/Music/Scrape.");
    clearButton.onClick = [this] { processor.clearSample(); };
    addAndMakeVisible (clearButton);
    trimButton.setTooltip ("Cut the sample to the part between S and E for good. Saves a new WAV, the original stays.");
    trimButton.onClick = [this] { processor.trimToRegion(); };
    addAndMakeVisible (trimButton);

    // Aktionen
    playButton.setTooltip ("Play the sample at its original pitch");
    playButton.getProperties().set ("primary", true);
    playButton.onClick = [this] { processor.triggerPreview(); };
    addAndMakeVisible (playButton);

    normalizeButton.getProperties().set ("style", "labelled");
    normalizeButton.getProperties().set ("accent", accent2.toString());
    normalizeButton.setTooltip ("Normalise the dragged WAV to -1 dB. Off: keep the recorded level.");
    normalizeButton.setToggleState (processor.exportNormalize, juce::dontSendNotification);
    normalizeButton.onClick = [this] { processor.exportNormalize = normalizeButton.getToggleState(); };
    addAndMakeVisible (normalizeButton);

    dragPill.setTooltip ("Drag the trimmed sample as a WAV file into your DAW or Finder. A click shows the file in Finder.");
    addAndMakeVisible (dragPill);

    // Header
    chromaticButton.getProperties().set ("style", "keys");
    chromaticButton.getProperties().set ("accent", accent.toString());
    chromaticButton.setTooltip ("Chromatic: the pitch follows the MIDI key, the root key plays the original pitch. "
                                "Off: every key plays the sample at the same pitch.");
    addAndMakeVisible (chromaticButton);
    chromaticAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, ParamIDs::chromatic, chromaticButton);

    polyButton.getProperties().set ("style", "segment");
    polyButton.getProperties().set ("left", "MONO");
    polyButton.getProperties().set ("right", "POLY");
    polyButton.getProperties().set ("accent", accent.toString());
    polyButton.setTooltip ("Mono: a new key chokes the previous one. Poly: keys ring out together.");
    addAndMakeVisible (polyButton);
    polyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, ParamIDs::poly, polyButton);

    rootPill.setTooltip ("Root note: this key plays the sample at its original pitch. Click for the menu, double-click to type "
                         "a note (e.g. F#2). Auto uses the detected pitch of the trimmed part.");
    rootPill.onClick = [this] { showRootMenu(); };
    rootPill.onDoubleClick = [this] { juce::PopupMenu::dismissAllActiveMenus(); showRootEditor(); };
    addAndMakeVisible (rootPill);

    reverseButton.getProperties().set ("style", "labelled");
    reverseButton.getProperties().set ("accent", accent.toString());
    reverseButton.setTooltip ("Play the trimmed part backwards");
    addAndMakeVisible (reverseButton);
    reverseAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, ParamIDs::reverse, reverseButton);

    // Knobs
    auto& a = processor.apvts;
    kStart.setup      (*this, a, ParamIDs::start,      "Start",       accent, true);
    kLength.setup     (*this, a, ParamIDs::length,     "Length",      accent, true);
    kTranspose.setup  (*this, a, ParamIDs::transpose,  "Transpose",   accent, true);
    kVelocity.setup   (*this, a, ParamIDs::velocity,   "Velocity",    accent, true);
    kGain.setup       (*this, a, ParamIDs::gain,       "Gain",        accent2, true);
    kAttack.setup     (*this, a, ParamIDs::attack,     "Attack",      env, true);
    kHold.setup       (*this, a, ParamIDs::hold,       "Hold",        env, true);
    kDecay.setup      (*this, a, ParamIDs::decay,      "Decay",       env, true);
    kRelease.setup    (*this, a, ParamIDs::release,    "Release",     env, true);
    kPitchAmt.setup   (*this, a, ParamIDs::pitchAmt,   "Pitch Amt",   delayCol, true);
    kPitchDecay.setup (*this, a, ParamIDs::pitchDecay, "Pitch Decay", delayCol, true);
    kTone.setup       (*this, a, ParamIDs::tone,       "Tone",        delayCol, true);
    kLowCut.setup     (*this, a, ParamIDs::lowCut,     "Low Cut",     delayCol, true);
    kHighCut.setup    (*this, a, ParamIDs::highCut,    "High Cut",    delayCol, true);
    kTone.slider.getProperties().set ("bipolar", true);
    kTranspose.slider.getProperties().set ("bipolar", true);
    kPitchAmt.slider.getProperties().set ("bipolar", true);
    kDecay.slider.setTooltip ("Off = the sample plays to the end of the trimmed part");
    kRelease.slider.setTooltip ("Off = one-shot: the sample plays to the end even after you let go of the key");
    kHold.slider.setTooltip ("How long the sample stays at full level before Decay starts");

    mRec   = { "RECORD",        recRed, {} };
    mPlay  = { "PLAYBACK",      accent, {} };
    mAmp   = { "AMP",           env,    {} };
    mPitch = { "PITCH + TONE",  delayCol, {} };

    processor.onArmPage = [this] (bool on) { browser.armPage (on); };
    processor.addChangeListener (this);

    waveform.setPeaks (processor.getPeaks());

    const bool tapOk = ProcessTap::isSupported();
    if (! tapOk)
        processor.setCaptureSource (CaptureSource::page);
    updateSourceLabel();

    setSize (windowW, windowH);
    updateInfo();
    startTimerHz (30);
}

ScrapeEditor::~ScrapeEditor()
{
    stopTimer();
    if (processor.isRecording())
        processor.stopRecording();
    processor.onArmPage = nullptr;
    processor.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

//==============================================================================
void ScrapeEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bgTop, 0.0f, 0.0f, bgBottom, 0.0f, (float) getHeight(), false));
    g.fillAll();

    // Logo: fuenf Balken
    {
        const float x0 = (float) logoArea.getX(), y0 = (float) logoArea.getCentreY();
        const float hs[] = { 6.0f, 14.0f, 20.0f, 11.0f, 5.0f };
        for (int i = 0; i < 5; ++i)
        {
            g.setColour (i % 2 == 0 ? accent : accent2);
            g.fillRoundedRectangle (x0 + (float) i * 6.5f, y0 - hs[i] * 0.5f, 4.0f, hs[i], 2.0f);
        }
    }
    g.setColour (text);
    g.setFont (juce::FontOptions (21.0f, juce::Font::bold));
    g.drawText ("SCRAPE", logoArea.getX() + 40, logoArea.getY(), 100, logoArea.getHeight(), juce::Justification::centredLeft);
    g.setColour (textDim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("by Dani Koenig  \xc2\xb7  v")) + JucePlugin_VersionString,
                logoArea.getX() + 130, logoArea.getY() + 4, 170, logoArea.getHeight(), juce::Justification::centredLeft);

    for (auto* m : { &mRec, &mPlay, &mAmp, &mPitch })
    {
        auto r = m->bounds.toFloat();
        g.setColour (card);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (cardBorder);
        g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
        if (m != &mRec)
        {
            g.setColour (m->colour);
            g.fillEllipse (r.getX() + 14.0f, r.getY() + 12.0f, 7.0f, 7.0f);
            g.setColour (text);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (m->title, (int) r.getX() + 28, (int) r.getY() + 7, 160, 18, juce::Justification::centredLeft);
        }
    }
}

void ScrapeEditor::resized()
{
    frameOverlay.attach (*this, 0.0f);
    auto r = getLocalBounds().reduced (margin);

    // Header
    auto header = r.removeFromTop (headerH);
    logoArea = header.removeFromLeft (310);
    chromaticButton.setBounds (header.removeFromRight (118).reduced (0, 7));
    header.removeFromRight (10);
    polyButton.setBounds (header.removeFromRight (96).reduced (0, 7));
    header.removeFromRight (10);
    rootBounds = header.removeFromRight (200).reduced (0, 6);
    rootPill.setBounds (rootBounds);
    r.removeFromTop (10);

    // Rechte Spalte
    auto right = r.removeFromRight (rightW);
    r.removeFromRight (margin - 2);
    browser.setBounds (r);

    mRec.bounds = right.removeFromTop (96);
    {
        auto c = mRec.bounds.reduced (14, 10);
        recButton.setBounds (c.removeFromLeft (76).withSizeKeepingCentre (76, 76));
        c.removeFromLeft (14);
        auto side = c.removeFromRight (112);
        sourceButton.setBounds (side.removeFromTop (26));
        side.removeFromTop (8);
        auto row = side.removeFromTop (26);
        clearButton.setBounds (row.removeFromLeft (52));
        row.removeFromLeft (8);
        trimButton.setBounds (row);
        auto top = c.removeFromTop (34);
        timeLabel.setBounds (top);
        levelBar.setBounds (c.removeFromTop (8).reduced (0, 0).withWidth (juce::jmin (c.getWidth(), 200)));
        c.removeFromTop (6);
        statusLabel.setBounds (c.withTrimmedRight (0).withHeight (juce::jmin (c.getHeight(), 40)));
    }

    right.removeFromTop (8);
    waveform.setBounds (right.removeFromTop (140));
    right.removeFromTop (8);

    auto actions = right.removeFromTop (34);
    dragPill.setBounds (actions.removeFromLeft (190));
    actions.removeFromLeft (8);
    playButton.setBounds (actions.removeFromLeft (70));
    actions.removeFromLeft (8);
    normalizeButton.setBounds (actions);
    right.removeFromTop (14);

    // Module unten: drei Karten
    const int cardH = (right.getHeight() - 2 * 7) / 3;
    mPlay.bounds  = right.removeFromTop (cardH);
    right.removeFromTop (7);
    mAmp.bounds   = right.removeFromTop (cardH);
    right.removeFromTop (7);
    mPitch.bounds = right.removeFromTop (cardH);

    auto knobArea = [] (const juce::Rectangle<int>& b) { return b.reduced (8, 0).withTrimmedTop (26).withTrimmedBottom (6); };
    Knob::layoutRow (knobArea (mPlay.bounds), { &kStart, &kLength, &kTranspose, &kVelocity, &kGain }, 14);
    reverseButton.setBounds (mPlay.bounds.getRight() - 106, mPlay.bounds.getY() + 5, 94, 18);
    Knob::layoutRow (knobArea (mAmp.bounds), { &kAttack, &kHold, &kDecay, &kRelease }, 14);
    Knob::layoutRow (knobArea (mPitch.bounds), { &kPitchAmt, &kPitchDecay, &kTone, &kLowCut, &kHighCut }, 14);
}

//==============================================================================
bool ScrapeEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (ScrapeProcessor::isSupportedFile (juce::File (f)))
            return true;
    return false;
}

void ScrapeEditor::filesDropped (const juce::StringArray& files, int, int)
{
    waveform.setDragHover (false);
    for (auto& f : files)
        if (ScrapeProcessor::isSupportedFile (juce::File (f)) && processor.loadSample (juce::File (f), true))
            break;
}

void ScrapeEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    waveform.setPeaks (processor.getPeaks());
    updateSourceLabel();
    updateInfo();
}

void ScrapeEditor::timerCallback()
{
    const bool rec = processor.isRecording();
    recButton.setToggleState (rec, juce::dontSendNotification);
    recButton.repaint();
    waveform.setRecording (rec);
    sourceButton.setEnabled (! rec);
    clearButton.setEnabled (! rec && processor.hasSample());
    trimButton.setEnabled (! rec && processor.hasSample() && processor.isTrimmed());

    auto& recorder = processor.getRecorder();
    if (rec)
    {
        timeLabel.setText (formatTime (recorder.getSeconds()), juce::dontSendNotification);
        timeLabel.setColour (juce::Label::textColourId, recRed);
        levelBar.setValue (recorder.getLevel());
        waveform.setLive (recorder.getLivePeaks (700));
    }
    else
    {
        timeLabel.setText (formatTime (processor.hasSample() ? processor.getRegionSeconds() : 0.0), juce::dontSendNotification);
        timeLabel.setColour (juce::Label::textColourId, processor.hasSample() ? text : textDim);
        levelBar.setValue (processor.getOutputPeak());
    }

    const auto status = processor.getStatusText();
    if (statusLabel.getText() != status)
        statusLabel.setText (status, juce::dontSendNotification);

    waveform.refresh();
}

void ScrapeEditor::updateInfo()
{
    const float root = processor.getEffectiveRoot();
    const int ov = processor.getRootOverride();
    const auto det = processor.getDetectedPitch();

    juce::String note = "C3", mode;
    bool dim = true;

    if (ov >= 0)
    {
        note = PitchDetector::noteName (ov);
        mode = "manual";
        dim = false;
    }
    else if (ov == rootNone)
        mode = "default";
    else if (root > noPitch + 1.0f)
    {
        const int midi = (int) std::round (root);
        const int cents = (int) std::round ((root - (float) midi) * 100.0f);
        note = PitchDetector::noteName (midi);
        mode = juce::String (processor.isRootFromFileName() ? "file name" : "detected")
               + (cents != 0 && ! processor.isRootFromFileName() ? juce::String::formatted (" %+dc", cents) : juce::String());
        dim = false;
    }
    else
        mode = processor.hasSample() ? (det.tonal ? "default" : "no pitch") : "auto";

    rootPill.set (note, mode, dim);
}

//==============================================================================
void ScrapeEditor::showRootMenu()
{
    const auto det = processor.getDetectedPitch();
    const int ov = processor.getRootOverride();
    const bool hasSample = processor.hasSample();

    juce::PopupMenu m;
    m.addSectionHeader ("Root note (this key = original pitch)");
    m.addItem (1, det.tonal ? (processor.isRootFromFileName() ? "Auto (from file name: " : "Auto (detected ")
                              + PitchDetector::noteName ((int) std::round (det.midi)) + ")"
                            : juce::String (hasSample ? "Auto (no pitch detected)" : "Auto"), true, ov == rootAuto);
    m.addItem (2, "Default (C3 = original pitch)", true, ov == rootNone);
    m.addItem (3, "Type root note...  (or double-click)");
    m.addSeparator();
    for (int oct = -1; oct <= 6; ++oct)
    {
        juce::PopupMenu sub;
        for (int n = 0; n < 12; ++n)
        {
            const int midi = (oct + 2) * 12 + n;
            sub.addItem (100 + midi, PitchDetector::noteName (midi), true, ov == midi);
        }
        m.addSubMenu ("Octave " + juce::String (oct), sub, true, nullptr, ov >= (oct + 2) * 12 && ov < (oct + 3) * 12);
    }

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&rootPill),
                     [safe = juce::Component::SafePointer<ScrapeEditor> (this)] (int res)
                     {
                         if (safe == nullptr || res == 0) return;
                         auto& self = *safe;
                         if (res == 1)        self.processor.setRootOverride (rootAuto);
                         else if (res == 2)   self.processor.setRootOverride (rootNone);
                         else if (res == 3)   self.showRootEditor();
                         else if (res >= 100) self.processor.setRootOverride (res - 100);
                     });
}

void ScrapeEditor::showRootEditor()
{
    if (rootEditor == nullptr)
    {
        rootEditor = std::make_unique<juce::TextEditor>();
        rootEditor->setFont (juce::FontOptions (13.0f, juce::Font::bold));
        rootEditor->setColour (juce::TextEditor::backgroundColourId, inset);
        rootEditor->setColour (juce::TextEditor::textColourId, text);
        rootEditor->setColour (juce::TextEditor::outlineColourId, accent2);
        rootEditor->setColour (juce::TextEditor::focusedOutlineColourId, accent2);
        rootEditor->setJustification (juce::Justification::centredLeft);
        rootEditor->setIndents (8, 4);
        rootEditor->setTextToShowWhenEmpty ("e.g. F#2, Eb1, auto", textDim);
        rootEditor->onReturnKey = [this] { applyRootText(); };
        rootEditor->onEscapeKey = [this] { rootEditor->setVisible (false); };
        rootEditor->onFocusLost = [this] { rootEditor->setVisible (false); };
        addChildComponent (*rootEditor);
    }
    const float root = processor.getEffectiveRoot();
    rootEditor->setText (root > noPitch + 1.0f ? PitchDetector::noteName ((int) std::round (root)) : juce::String(),
                         juce::dontSendNotification);
    rootEditor->setBounds (rootBounds);
    rootEditor->setVisible (true);
    rootEditor->grabKeyboardFocus();
    rootEditor->selectAll();
}

void ScrapeEditor::applyRootText()
{
    const auto t = rootEditor->getText().trim().toLowerCase();
    if (t == "auto" || t.isEmpty())
        processor.setRootOverride (rootAuto);
    else if (t == "off" || t == "-" || t == "none" || t == "default")
        processor.setRootOverride (rootNone);
    else
    {
        const int midi = PitchDetector::parseNoteName (t);
        if (midi < 0)
        {
            rootEditor->setColour (juce::TextEditor::outlineColourId, clip);   // ungueltig
            rootEditor->repaint();
            return;
        }
        processor.setRootOverride (midi);
    }
    rootEditor->setColour (juce::TextEditor::outlineColourId, accent2);
    rootEditor->setVisible (false);
}

//==============================================================================
void ScrapeEditor::updateSourceLabel()
{
    juce::String t = "TAP";
    switch (processor.getCaptureSource())
    {
        case CaptureSource::page:  t = "PAGE"; break;
        case CaptureSource::input:
        {
            const int c = processor.getInputChannel() + 1;
            t = "IN " + juce::String (c) + (processor.getInputChannelCount() == 2 ? "/" + juce::String (c + 1) : juce::String());
            break;
        }
        default: break;
    }
    sourceButton.setButtonText (t + "  v");
}

void ScrapeEditor::showSourceMenu()
{
    const auto cur = processor.getCaptureSource();
    juce::PopupMenu m;
    m.addItem (1, "TAP  (system sound of the page)", ProcessTap::isSupported(), cur == CaptureSource::tap);
    m.addItem (2, "PAGE  (inside the web page)", true, cur == CaptureSource::page);
    m.addSeparator();

    struct Pick { juce::String device; int first, count; };
    auto picks = std::make_shared<std::vector<Pick>>();
    auto devices = InputCapture::listInputs();
    // Virtuelle Loopback-Geraete (Loopback, BlackHole, Soundflower ...) zuerst: das sind die, die Systemton liefern
    const auto isLoop = [] (const juce::String& n)
    {
        return n.containsIgnoreCase ("loopback") || n.containsIgnoreCase ("blackhole") || n.containsIgnoreCase ("soundflower")
            || n.containsIgnoreCase ("ishowu") || n.containsIgnoreCase ("vb-cable") || n.containsIgnoreCase ("audio hijack");
    };
    std::stable_sort (devices.begin(), devices.end(), [&] (const auto& x, const auto& y) { return isLoop (x.name) && ! isLoop (y.name); });
    if (devices.empty())
        m.addItem (-1, "INPUT: no audio input found", false, false);

    for (auto& d : devices)
    {
        juce::PopupMenu sub;
        const int n = d.channelNames.size();
        for (int c = 0; c + 1 < n; c += 2)
        {
            picks->push_back ({ d.name, c, 2 });
            const bool on = cur == CaptureSource::input && processor.getInputDevice() == d.name
                            && processor.getInputChannel() == c && processor.getInputChannelCount() == 2;
            sub.addItem (1000 + (int) picks->size() - 1, juce::String (c + 1) + "/" + juce::String (c + 2), true, on);
        }
        sub.addSeparator();
        for (int c = 0; c < n; ++c)
        {
            picks->push_back ({ d.name, c, 1 });
            const bool on = cur == CaptureSource::input && processor.getInputDevice() == d.name
                            && processor.getInputChannel() == c && processor.getInputChannelCount() == 1;
            sub.addItem (1000 + (int) picks->size() - 1, juce::String (c + 1), true, on);
        }
        m.addSubMenu (juce::String (isLoop (d.name) ? "INPUT (loopback): " : "INPUT: ") + d.name, sub, true, nullptr, cur == CaptureSource::input && processor.getInputDevice() == d.name);
    }

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&sourceButton),
                     [safe = juce::Component::SafePointer<ScrapeEditor> (this), picks] (int res)
                     {
                         if (safe == nullptr || res <= 0) return;
                         if (res == 1)      safe->processor.setCaptureSource (CaptureSource::tap);
                         else if (res == 2) safe->processor.setCaptureSource (CaptureSource::page);
                         else if (res >= 1000 && (size_t) (res - 1000) < picks->size())
                         {
                             const auto& p = (*picks)[(size_t) (res - 1000)];
                             safe->processor.setInputChoice (p.device, p.first, p.count);
                         }
                     });
}
