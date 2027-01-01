#include "PluginEditor.h"
#include "Colours.h"
#include <cmath>


namespace
{
    constexpr int minW = 1280, minH = 780;   // nur groesser ziehbar: so bleiben die Knoepfe gut greifbar (Verhaeltnis etwa 16:9.5)
    constexpr int margin = 14;
    constexpr int headerH = 44;

    juce::String formatTime (double s)
    {
        const int m = (int) (s / 60.0);
        return juce::String (m).paddedLeft ('0', 2) + ":" + juce::String (s - m * 60.0, 1).paddedLeft ('0', 4);
    }
}

//==============================================================================
void RecButton::paintButton (juce::Graphics& g, bool over, bool)
{
    SCRAPE_THEME (ScrapeLookAndFeel::of (*this))
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const bool on = getToggleState();
    g.setColour (on ? recRed.withAlpha (0.22f) : inset);
    g.fillEllipse (r);
    g.setColour (on ? recRed : (over ? text : cardBorder.brighter (0.35f)));
    g.drawEllipse (r, 2.5f);
    g.setColour (recRed);
    if (on)
        g.fillRoundedRectangle (juce::Rectangle<float> (24.0f, 24.0f).withCentre (r.getCentre()), 5.0f);
    else
        g.fillEllipse (juce::Rectangle<float> (30.0f, 30.0f).withCentre (r.getCentre()));
}

void MenuButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    SCRAPE_THEME (ScrapeLookAndFeel::of (*this))
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (over || down ? cardBorder : inset);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (cardBorder.brighter (0.15f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    g.setColour (text);
    for (int i = -1; i <= 1; ++i)
        g.fillRect (juce::Rectangle<float> (16.0f, 2.0f).withCentre ({ r.getCentreX(), r.getCentreY() + 5.0f * (float) i }));
}

void LevelBar::paint (juce::Graphics& g)
{
    SCRAPE_THEME (ScrapeLookAndFeel::of (*this))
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
    SCRAPE_THEME (ScrapeLookAndFeel::of (*this))
    auto r = getLocalBounds().toFloat();
    const bool hover = isMouseOver();
    g.setColour (hover ? cardBorder : inset);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (cardBorder.brighter (hover ? 0.3f : 0.0f));
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    auto t = getLocalBounds().reduced (10, 0);
    g.setColour (textDim);
    g.setFont (F (10.0f, juce::Font::bold));
    g.drawText ("ROOT", t.removeFromLeft (34), juce::Justification::centredLeft);
    g.setColour (dim ? textDim : accent2);
    g.setFont (F (14.0f, juce::Font::bold));
    g.drawText (noteText, t.removeFromLeft (38), juce::Justification::centredLeft);
    g.setColour (textDim);
    g.setFont (F (10.0f));
    g.drawText (modeText, t, juce::Justification::centredRight);
}

void DragPill::paint (juce::Graphics& g)
{
    SCRAPE_THEME (ScrapeLookAndFeel::of (*this))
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
    g.setFont (F (11.5f, juce::Font::bold));
    juce::String label = "DRAG SAMPLE  (WAV)";
    if (processor.isSliceOn() && processor.getNumSlices() > 0)
    {
        const int sel = processor.getSelectedSlice();
        label = sel >= 0 ? "DRAG SLICE " + juce::String (sel + 1).paddedLeft ('0', 2) + "  (WAV)"
                         : "DRAG ALL " + juce::String (processor.getNumSlices()) + " SLICES";
    }
    g.drawText (label, r.withTrimmedLeft (36.0f), juce::Justification::centredLeft);
}

void DragPill::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || e.getDistanceFromDragStart() < 6 || ! processor.hasSample())
        return;
    dragStarted = true;

    juce::StringArray paths;
    if (processor.isSliceOn() && processor.getNumSlices() > 0)
    {
        for (auto& f : processor.exportSlices (processor.getSelectedSlice()))
            paths.add (f.getFullPathName());
    }
    else
    {
        const auto file = processor.exportTrimmed();
        if (file.existsAsFile())
            paths.add (file.getFullPathName());
    }
    if (! paths.isEmpty())
        juce::DragAndDropContainer::performExternalDragDropOfFiles (paths, false, this, nullptr);
}

void DragPill::mouseUp (const juce::MouseEvent& e)
{
    // Klick ohne Ziehen: Datei schreiben und im Finder zeigen
    if (! dragStarted && e.mouseWasClicked() && processor.hasSample())
    {
        if (processor.isSliceOn() && processor.getNumSlices() > 0)
        {
            const auto files = processor.exportSlices (processor.getSelectedSlice());
            if (! files.empty())
                files.front().revealToUser();
        }
        else
        {
            const auto file = processor.exportTrimmed();
            if (file.existsAsFile())
                file.revealToUser();
        }
    }
    dragStarted = false;
}

//==============================================================================
PermissionHint::PermissionHint()
{
    openButton.getProperties().set ("fill", ShooterColours::accent.toString());
    openButton.setToggleState (true, juce::dontSendNotification);
    openButton.setTooltip ("Opens System Settings > Privacy & Security > Screen & System Audio Recording");
    openButton.onClick  = [this] { if (onOpen)  onOpen(); };
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (openButton);
    addAndMakeVisible (closeButton);
}

void PermissionHint::paint (juce::Graphics& g)
{
    SCRAPE_THEME (ScrapeLookAndFeel::of (*this))
    auto r = getLocalBounds().toFloat();
    g.setColour (card);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (accent);
    g.drawRoundedRectangle (r.reduced (0.75f), 8.0f, 1.5f);

    auto t = getLocalBounds().reduced (14, 8);
    t.removeFromBottom (28);
    g.setColour (text);
    g.setFont (F (13.5f, juce::Font::bold));
    g.drawFittedText ("macOS does not let " + appName + " record the browser sound", t.removeFromTop (20), juce::Justification::centredLeft, 1, 0.8f);
    g.setColour (text.withAlpha (0.8f));
    g.setFont (F (12.0f));
    const int lineH = juce::jlimit (15, 20, t.getHeight() / 3);
    for (const auto& line : { juce::String ("1.  Open the settings, go to \"System Audio Recording Only\" and click +"),
                              "2.  Add " + appName + " and switch it on",
                              "3.  Quit " + appName + " completely and start it again" })
        g.drawFittedText (line, t.removeFromTop (lineH), juce::Justification::centredLeft, 1, 0.8f);
}

void PermissionHint::resized()
{
    auto r = getLocalBounds().reduced (14, 8).removeFromBottom (26);
    openButton.setBounds (r.removeFromLeft (150));
    r.removeFromLeft (8);
    closeButton.setBounds (r.removeFromLeft (70));
}

//==============================================================================
ScrapeEditor::ScrapeEditor (ScrapeProcessor& p)
    : AudioProcessorEditor (&p), processor (p), browser (p), waveform (p), dragPill (p), sliceBar (p)
{
    using namespace ShooterColours;   // Rollen, siehe Theme.h
    lnf.setTheme (processor.theme);
    setLookAndFeel (&lnf);

    addAndMakeVisible (browser);
    addAndMakeVisible (waveform);
    waveform.onTrimChanged = [this] { processor.redetectRoot(); };

    permissionHint.setAppName (ProcessTap::getHostAppName());
    permissionHint.onOpen  = [] { ProcessTap::openPrivacySettings(); };
    permissionHint.onClose = [this] { processor.dismissPermissionHint(); };
    addChildComponent (permissionHint);

    // Aufnahme
    recButton.setClickingTogglesState (false);
    recButton.setTooltip ("Record the sound of the page. Press again to stop: the take lands in the editor below and the page is paused.");
    recButton.onClick = [this]
    {
        if (processor.isRecording()) processor.stopRecording();
        else                         processor.startRecording();
    };
    addAndMakeVisible (recButton);

    timeLabel.setJustificationType (juce::Justification::centredLeft);
    timeLabel.setText ("00:00.0", juce::dontSendNotification);
    addAndMakeVisible (timeLabel);

    statusLabel.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (statusLabel);
    addAndMakeVisible (levelBar);

    sourceButton.setTooltip ("Where the sound comes from. BROWSER: the sound of the built-in browser (macOS has to allow your DAW to record system audio). "
                             "IN: any audio input, e.g. a loopback channel pair, if BROWSER does not work for you.");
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
    playButton.getProperties().set ("block", true);
    playButton.onClick = [this]
    {
        // Mit Loop laeuft die Vorschau endlos: erneutes Druecken stoppt sie
        if (processor.apvts.getRawParameterValue (ParamIDs::loop)->load() > 0.5f && processor.isSounding())
            processor.stopPlayback();
        else
            processor.triggerPreview();
    };
    addAndMakeVisible (playButton);

    normalizeButton.getProperties().set ("style", "labelled");
    normalizeButton.getProperties().set ("accent", accent2.toString());
    normalizeButton.setTooltip ("Normalise the dragged WAV to -1 dB. Off: keep the recorded level.");
    normalizeButton.setToggleState (processor.exportNormalize, juce::dontSendNotification);
    normalizeButton.onClick = [this] { processor.exportNormalize = normalizeButton.getToggleState(); };
    addAndMakeVisible (normalizeButton);

    dragPill.setTooltip ("Drag the trimmed sample as a WAV file into your DAW or Finder. A click shows the file in Finder. "
                         "In slice mode: drags the selected slice, or all slices as single files if none is selected.");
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

    rootPill.setTooltip ("Root note: this key plays the sample at its original pitch. Click to pick a note and an octave, "
                         "or to let Scrape detect the pitch.");
    rootPill.onClick = [this] { showRootPicker(); };
    addAndMakeVisible (rootPill);

    sliceButton.getProperties().set ("fill", delayCol.toString());
    sliceButton.setTooltip ("Slice mode on / off: cut the trimmed part into slices and play one slice per key, starting on C1 "
                            "(like Ableton Simpler). The sensitivity is below the waveform.");
    sliceButton.onClick = [this] { processor.setSliceOn (! processor.isSliceOn()); };
    addAndMakeVisible (sliceButton);

    browserButton.getProperties().set ("fill", accent2.toString());
    browserButton.setTooltip ("Show or hide the built-in browser. Hidden: the page is paused and the plugin uses the full width. "
                              "Record other apps (Spotify, Safari ...) through an audio input, e.g. a loopback.");
    browserButton.onClick = [this]
    {
        processor.browserCollapsed = ! processor.browserCollapsed;
        applyBrowserState();
    };
    addAndMakeVisible (browserButton);
    addAndMakeVisible (sliceBar);

    menuButton.setTooltip ("Themes, keyboard range of the slices, INIT");
    menuButton.onClick = [this] { showMainMenu(); };
    addAndMakeVisible (menuButton);

    reverseButton.getProperties().set ("style", "block");
    reverseButton.getProperties().set ("accent", accent.toString());
    reverseButton.setTooltip ("Play the trimmed part backwards");
    addAndMakeVisible (reverseButton);
    reverseAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, ParamIDs::reverse, reverseButton);

    loopButton.getProperties().set ("style", "block");
    loopButton.getProperties().set ("accent", accent.toString());
    loopButton.setTooltip ("Repeat the trimmed part while the key is held. Not used in slice mode.");
    addAndMakeVisible (loopButton);
    loopAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, ParamIDs::loop, loopButton);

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
    kHold.slider.setTooltip ("How long the sample stays at full level before Decay starts. Works only when Decay is set (Decay Off = no fade out).");

    mRec   = { "RECORD",        ShooterColours::clip, {} };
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

    setWantsKeyboardFocus (true);
    applyBrowserState();
    setResizable (true, true);
    setResizeLimits (minW, minH, 2600, 1500);
    setSize (juce::jlimit (minW, 2600, processor.editorWidth), juce::jlimit (minH, 1500, processor.editorHeight));
    updateInfo();
    applyTheme();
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
    SCRAPE_THEME (ScrapeLookAndFeel::of (*this))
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
    g.setFont (F (32.0f, juce::Font::bold));
    const auto titleFont = F (32.0f, juce::Font::bold);
    juce::GlyphArrangement ga;
    ga.addLineOfText (titleFont, "SCRAPE", 0.0f, 0.0f);
    const int titleW = (int) std::ceil (ga.getBoundingBox (0, -1, true).getWidth());
    g.drawText ("SCRAPE", logoArea.getX() + 44, logoArea.getY(), titleW + 4, logoArea.getHeight(), juce::Justification::centredLeft);
    g.setColour (textDim);
    g.setFont (F (11.0f));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("by Dani Koenig  \xc2\xb7  v")) + JucePlugin_VersionString,
                logoArea.getX() + 44 + titleW + 8, logoArea.getY(), 200, logoArea.getHeight() - 7, juce::Justification::bottomLeft);

    for (auto* m : { &mRec, &mPlay, &mAmp, &mPitch })
    {
        auto r = m->bounds.toFloat();
        g.setColour (card);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (cardBorder);
        g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
        if (m != &mRec)
        {
            g.setColour (TH.role (m->colour));
            g.fillEllipse (r.getX() + 14.0f, r.getY() + 12.0f, 7.0f, 7.0f);
            g.setColour (text);
            g.setFont (F (12.0f, juce::Font::bold));
            g.drawText (m->title, (int) r.getX() + 28, (int) r.getY() + 7, 160, 18, juce::Justification::centredLeft);
        }
    }
}

void ScrapeEditor::resized()
{
    frameOverlay.attach (*this, 0.0f);
    processor.editorWidth = getWidth();
    processor.editorHeight = getHeight();
    auto r = getLocalBounds().reduced (margin);

    // Header
    auto header = r.removeFromTop (headerH);
    logoArea = header.removeFromLeft (400);
    menuButton.setBounds (header.removeFromRight (34).reduced (0, 9));
    header.removeFromRight (10);
    chromaticButton.setBounds (header.removeFromRight (118).reduced (0, 7));
    header.removeFromRight (10);
    polyButton.setBounds (header.removeFromRight (96).reduced (0, 7));
    header.removeFromRight (10);
    sliceButton.setBounds (header.removeFromRight (86).reduced (0, 7));
    header.removeFromRight (10);
    browserButton.setBounds (header.removeFromRight (96).reduced (0, 7));
    header.removeFromRight (10);
    rootPill.setBounds (header.removeFromRight (200).reduced (0, 6));
    r.removeFromTop (10);

    // Rechte Spalte: waechst mit dem Fenster, die Wellenform nimmt die Mehrhoehe
    juce::Rectangle<int> right;
    if (processor.browserCollapsed)
    {
        // Browser zu: die rechte Spalte bekommt die Breite (bis 980 px), mittig
        const int w = juce::jmin (r.getWidth(), 980);
        right = r.withSizeKeepingCentre (w, r.getHeight());
        r = {};
    }
    else
    {
        const int rightW = juce::jlimit (440, 680, 458 + (getWidth() - 1280) / 3);
        right = r.removeFromRight (rightW);
        r.removeFromRight (margin - 2);
        browser.setBounds (r);
    }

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
    waveform.setBounds (right.removeFromTop (124 + juce::jmax (0, (getHeight() - minH) * 2 / 5)));
    right.removeFromTop (6);
    permissionHint.setBounds (waveform.getBounds());
    sliceBar.setBounds (right.removeFromTop (26));
    right.removeFromTop (8);

    auto actions = right.removeFromTop (34);
    normalizeButton.setBounds (actions.removeFromRight (104).withSizeKeepingCentre (104, 22));
    actions.removeFromRight (8);
    dragPill.setBounds (actions);
    right.removeFromTop (6);

    auto blocks = right.removeFromTop (30);
    const int gap = 6, bw = (blocks.getWidth() - 2 * gap) / 3;
    playButton.setBounds (blocks.removeFromLeft (bw));
    blocks.removeFromLeft (gap);
    reverseButton.setBounds (blocks.removeFromLeft (bw));
    blocks.removeFromLeft (gap);
    loopButton.setBounds (blocks);
    right.removeFromTop (10);

    // Module unten: drei Karten
    const int cardH = (right.getHeight() - 2 * 7) / 3;
    mPlay.bounds  = right.removeFromTop (cardH);
    right.removeFromTop (7);
    mAmp.bounds   = right.removeFromTop (cardH);
    right.removeFromTop (7);
    mPitch.bounds = right.removeFromTop (cardH);

    auto knobArea = [] (const juce::Rectangle<int>& b) { return b.reduced (8, 0).withTrimmedTop (26).withTrimmedBottom (6); };
    Knob::layoutRow (knobArea (mPlay.bounds), { &kStart, &kLength, &kTranspose, &kVelocity, &kGain }, 14);
    Knob::layoutRow (knobArea (mAmp.bounds), { &kAttack, &kHold, &kDecay, &kRelease }, 14);
    Knob::layoutRow (knobArea (mPitch.bounds), { &kPitchAmt, &kPitchDecay, &kTone, &kLowCut, &kHighCut }, 14);
}

//==============================================================================
bool ScrapeEditor::keyPressed (const juce::KeyPress& k)
{
    // Leertaste: Vorschau starten / stoppen (mit Loop sonst nicht zu beenden)
    if (k == juce::KeyPress::spaceKey && processor.hasSample())
    {
        if (processor.isSounding())
            processor.stopPlayback();
        else
            processor.triggerPreview();
        return true;
    }
    return false;
}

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

void ScrapeEditor::applyTheme()
{
    shownTheme = processor.theme;
    lnf.setTheme (shownTheme);
    SCRAPE_THEME (lnf.theme())
    sendLookAndFeelChange();
    frameOverlay.setFrameColour (TH.frame);
    timeLabel.setFont (F (28.0f, juce::Font::bold));
    statusLabel.setFont (F (11.0f));
    statusLabel.setColour (juce::Label::textColourId, textDim);
    for (auto* k : { &kStart, &kLength, &kTranspose, &kVelocity, &kGain, &kAttack, &kHold, &kDecay, &kRelease,
                     &kPitchAmt, &kPitchDecay, &kTone, &kLowCut, &kHighCut })
    {
        k->label.setFont (F (9.5f, juce::Font::bold));
        k->label.setColour (juce::Label::textColourId, textDim);
    }
    repaint();
}

void ScrapeEditor::showMainMenu()
{
    juce::PopupMenu m;
    m.setLookAndFeel (&lnf);
    m.addSectionHeader ("THEME");
    for (int i = 0; i < ScrapeTheme::count; ++i)
        m.addItem (i + 1, ScrapeTheme::get (i).name, true, i == processor.theme);
    m.addSeparator();
    processor.keyRange.addTo (m, "Slice 1", &lnf);
    m.addSeparator();
    m.addItem (60, "INIT: everything back to start (sample, slices, all knobs)", ! processor.isRecording());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton).withMinimumWidth (180),
                     [safe = juce::Component::SafePointer<ScrapeEditor> (this)] (int r)
                     {
                         if (safe == nullptr || r <= 0) return;
                         auto& proc = safe->processor;
                         if (const auto t = proc.keyRange.handle (r, "Slice 1"); t.isNotEmpty())
                             proc.say (t);
                         else if (r == 60)
                         {
                             proc.initAll();
                             safe->normalizeButton.setToggleState (proc.exportNormalize, juce::dontSendNotification);
                         }
                         else if (r <= ScrapeTheme::count)
                             proc.theme = r - 1;
                     });
}

void ScrapeEditor::timerCallback()
{
    if (processor.theme != shownTheme)
        applyTheme();
    if (const int k = processor.getSliceFirstKey(); k != shownFirstKey)
    {
        if (shownFirstKey >= 0)
            processor.say ("SLICE 1 ON " + KeyRange::name (k));
        shownFirstKey = k;
        waveform.repaint();
    }
    SCRAPE_THEME (lnf.theme())

    const bool rec = processor.isRecording();
    // Aufnahme beendet: die Seite anhalten, damit man gleich mit dem Sample arbeiten kann
    if (wasRecording && ! rec)
        browser.pauseMedia();
    wasRecording = rec;

    // Hold wirkt nur, wenn Decay eingestellt ist: sonst abgedunkelt
    {
        const bool decayOn = processor.apvts.getRawParameterValue (ParamIDs::decay)->load() < decayOffValue - 0.5f;
        kHold.slider.setAlpha (decayOn ? 1.0f : 0.4f);
        kHold.label.setAlpha (decayOn ? 1.0f : 0.4f);
    }
    recButton.setToggleState (rec, juce::dontSendNotification);
    recButton.repaint();
    waveform.setRecording (rec);
    sourceButton.setEnabled (! rec);
    clearButton.setEnabled (! rec && processor.hasSample());
    trimButton.setEnabled (! rec && processor.hasSample() && processor.isTrimmed());
    if (! rec)
        processor.updateSlices();
    sliceButton.setToggleState (processor.isSliceOn(), juce::dontSendNotification);
    sliceBar.refresh();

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

    processor.updatePermissionHint();
    permissionHint.setVisible (processor.isPermissionHintVisible());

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
namespace
{
    // Popup zum Waehlen des Grundtons: Note (C..B) und Oktave
    class RootPicker : public juce::Component
    {
    public:
        explicit RootPicker (ScrapeProcessor& p) : processor (p)
        {
            const int ov = processor.getRootOverride();
            const float eff = processor.getEffectiveRoot();
            int midi = ov >= 0 ? ov : (ov == rootNone || eff <= noPitch + 1.0f ? rootC3 : (int) std::round (eff));
            note = ((midi % 12) + 12) % 12;
            oct = midi / 12 - 2;

            static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            for (int i = 0; i < 12; ++i)
            {
                auto& b = noteButtons[i];
                b.setButtonText (names[i]);
                b.getProperties().set ("fill", ShooterColours::accent.toString());
                b.onClick = [this, i] { note = i; apply(); };
                addAndMakeVisible (b);
            }
            for (auto* b : { &octDown, &octUp })
                addAndMakeVisible (*b);
            octDown.onClick = [this] { oct = juce::jmax (-2, oct - 1); apply(); };
            octUp.onClick   = [this] { oct = juce::jmin (8, oct + 1);  apply(); };
            octLabel.setJustificationType (juce::Justification::centred);
            octLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            addAndMakeVisible (octLabel);

            detectButton.setTooltip ("Use the pitch found in the trimmed part");
            detectButton.onClick = [this] { processor.setRootOverride (rootAuto); refresh(); };
            resetButton.setTooltip ("Back to the default: C3 plays the original pitch");
            resetButton.onClick = [this] { note = 0; oct = 3; processor.setRootOverride (rootNone); refresh(); };
            addAndMakeVisible (detectButton);
            addAndMakeVisible (resetButton);

            setSize (300, 160);
            refresh();
        }

        void paint (juce::Graphics& g) override
        {
            SCRAPE_THEME (ScrapeLookAndFeel::of (*this))
            g.fillAll (card);
            g.setColour (textDim);
            g.setFont (F (10.0f, juce::Font::bold));
            g.drawText ("ROOT NOTE: THIS KEY PLAYS THE ORIGINAL PITCH", 12, 6, getWidth() - 24, 14, juce::Justification::centredLeft);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (12, 0);
            r.removeFromTop (26);
            for (int row = 0; row < 2; ++row)
            {
                auto line = r.removeFromTop (28);
                const int w = line.getWidth() / 6;
                for (int i = 0; i < 6; ++i)
                    noteButtons[row * 6 + i].setBounds (line.removeFromLeft (w).reduced (2));
                r.removeFromTop (2);
            }
            r.removeFromTop (6);
            auto oc = r.removeFromTop (28);
            octDown.setBounds (oc.removeFromLeft (44).reduced (2));
            octUp.setBounds (oc.removeFromRight (44).reduced (2));
            octLabel.setBounds (oc);
            r.removeFromTop (8);
            auto bottom = r.removeFromTop (26);
            detectButton.setBounds (bottom.removeFromLeft (bottom.getWidth() / 2).reduced (2, 0));
            resetButton.setBounds (bottom.reduced (2, 0));
        }

    private:
        void apply()
        {
            processor.setRootOverride (juce::jlimit (0, 127, (oct + 2) * 12 + note));
            refresh();
        }

        void refresh()
        {
            const bool manual = processor.getRootOverride() >= 0;
            for (int i = 0; i < 12; ++i)
                noteButtons[i].setToggleState (manual && i == note, juce::dontSendNotification);
            octLabel.setText ("Octave " + juce::String (oct) + (manual ? "   =   " + PitchDetector::noteName ((oct + 2) * 12 + note) : juce::String()),
                              juce::dontSendNotification);
        }

        ScrapeProcessor& processor;
        juce::TextButton noteButtons[12];
        juce::TextButton octDown { "-" }, octUp { "+" };
        juce::TextButton detectButton { "DETECT PITCH" }, resetButton { "RESET TO C3" };
        juce::Label octLabel;
        int note = 0, oct = 3;
    };

}

void ScrapeEditor::applyBrowserState()
{
    const bool collapsed = processor.browserCollapsed;
    if (collapsed && browser.isVisible())
        browser.pauseMedia();
    browser.setVisible (! collapsed);
    browserButton.setToggleState (! collapsed, juce::dontSendNotification);
    resized();
    repaint();
}

void ScrapeEditor::showRootPicker()
{
    juce::CallOutBox::launchAsynchronously (std::make_unique<RootPicker> (processor), rootPill.getBounds(), this);
}

//==============================================================================
void ScrapeEditor::updateSourceLabel()
{
    juce::String t = "BROWSER";
    switch (processor.getCaptureSource())
    {
        case CaptureSource::page:  t = "BROWSER"; break;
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
    // Browserton: TAP (macOS 14.2+) oder, auf aelteren Systemen, die Aufnahme innerhalb der Seite
    m.addSectionHeader ("FROM THE BROWSER");
    m.addItem (1, "Browser sound (direct)", true, cur != CaptureSource::input);
    m.addSeparator();
    m.addSectionHeader ("FROM AN AUDIO INPUT (LOOPBACK, LINE-IN, INTERFACE)");
    m.addItem (-2, "Route the sound to this input first (loopback)", false, false);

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
        m.addItem (-1, "No audio input found", false, false);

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
        m.addSubMenu (juce::String (isLoop (d.name) ? "Loopback: " : "Input: ") + d.name, sub, true, nullptr, cur == CaptureSource::input && processor.getInputDevice() == d.name);
    }

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&sourceButton),
                     [safe = juce::Component::SafePointer<ScrapeEditor> (this), picks] (int res)
                     {
                         if (safe == nullptr || res <= 0) return;
                         if (res == 1)      safe->processor.setCaptureSource (ProcessTap::isSupported() ? CaptureSource::tap : CaptureSource::page);
                         else if (res >= 1000 && (size_t) (res - 1000) < picks->size())
                         {
                             const auto& p = (*picks)[(size_t) (res - 1000)];
                             safe->processor.setInputChoice (p.device, p.first, p.count);
                         }
                     });
}
