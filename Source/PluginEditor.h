#pragma once

#include "PluginProcessor.h"
#include "FrameOverlay.h"
#include "Look.h"
#include "Knob.h"
#include "WaveformView.h"
#include "BrowserPanel.h"
#include <juce_audio_utils/juce_audio_utils.h>

// Aufnahme-Knopf: roter Kreis, waehrend der Aufnahme ein Stopp-Quadrat
class RecButton : public juce::Button
{
public:
    RecButton() : juce::Button ("rec") {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

// Waagrechter Pegelbalken
class LevelBar : public juce::Component
{
public:
    void setValue (float v) { if (std::abs (v - value) > 0.002f) { value = v; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    float value = 0.0f;
};

// Slice-Leiste unter der Wellenform: Empfindlichkeit und Taste des ersten Slice
class SliceBar : public juce::Component
{
public:
    explicit SliceBar (ScrapeProcessor& p) : processor (p)
    {
        sens.setSliderStyle (juce::Slider::LinearHorizontal);
        sens.setTextBoxStyle (juce::Slider::TextBoxRight, false, 38, 20);
        sens.setRange (0.0, 99.0, 1.0);
        sens.setTooltip ("Slice sensitivity: more slices with higher values. Moving it switches the slice mode on.");
        sens.onValueChange = [this]
        {
            if (updating)
                return;
            processor.setSliceSens ((float) sens.getValue() / 99.0f);
            if (! processor.isSliceOn())
                processor.setSliceOn (true);
        };
        addAndMakeVisible (sens);

        for (auto* b : { &keyDown, &keyUp })
            addAndMakeVisible (*b);
        keyDown.setTooltip ("First slice one key lower (Shift: one octave)");
        keyUp.setTooltip ("First slice one key higher (Shift: one octave)");
        keyDown.onClick = [this] { step (-1); };
        keyUp.onClick   = [this] { step (1); };

        keyLabel.setJustificationType (juce::Justification::centred);
        keyLabel.setTooltip ("Keys of the slices: the first slice plays on the first key, every further slice on the next key");
        addAndMakeVisible (keyLabel);
        refresh();
    }

    void refresh()
    {
        const bool on = processor.isSliceOn();
        setAlpha (on ? 1.0f : 0.55f);
        if (! sens.isMouseButtonDown())
        {
            updating = true;
            sens.setValue (juce::roundToInt (processor.getSliceSens() * 99.0f), juce::dontSendNotification);
            updating = false;
        }
        const int first = processor.getSliceFirstKey();
        const int num = juce::jmax (1, processor.getNumSlices());
        const auto t = PitchDetector::noteName (first) + " - " + PitchDetector::noteName (first + num - 1);
        if (t != keyLabel.getText())
            keyLabel.setText (t, juce::dontSendNotification);
    }

    void lookAndFeelChanged() override
    {
        SCRAPE_THEME (ScrapeLookAndFeel::of (*this))
        sens.setColour (juce::Slider::trackColourId, delayCol);
        sens.setColour (juce::Slider::thumbColourId, text);
        sens.setColour (juce::Slider::backgroundColourId, knobTrack);
        sens.setColour (juce::Slider::textBoxTextColourId, text);
        sens.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        keyLabel.setFont (F (11.5f, juce::Font::bold));
        keyLabel.setColour (juce::Label::textColourId, text);
    }

    void paint (juce::Graphics& g) override
    {
        SCRAPE_THEME (ScrapeLookAndFeel::of (*this))
        g.setColour (textDim);
        g.setFont (F (10.0f, juce::Font::bold));
        g.drawText ("SENS", 0, 0, 52, getHeight(), juce::Justification::centredLeft);
        g.drawText ("KEYS", keyDown.getX() - 36, 0, 34, getHeight(), juce::Justification::centredRight);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        r.removeFromLeft (52);
        auto right = r.removeFromRight (36 + 26 + 78 + 26);
        right.removeFromLeft (36);
        keyDown.setBounds (right.removeFromLeft (26).reduced (0, 3));
        keyUp.setBounds (right.removeFromRight (26).reduced (0, 3));
        keyLabel.setBounds (right);
        r.removeFromRight (8);
        sens.setBounds (r);
    }

private:
    void step (int dir)
    {
        const int d = juce::ModifierKeys::currentModifiers.isShiftDown() ? 12 : 1;
        processor.setSliceFirstKey (processor.getSliceFirstKey() + dir * d);
        refresh();
    }

    ScrapeProcessor& processor;
    juce::Slider sens;
    juce::TextButton keyDown { "<" }, keyUp { ">" };
    juce::Label keyLabel;
    bool updating = false;
};

// Root-Note-Anzeige: Klick = Popup mit Note und Oktave
class RootPill : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onClick;
    void set (const juce::String& note, const juce::String& mode, bool dimmed)
    {
        if (note != noteText || mode != modeText || dimmed != dim) { noteText = note; modeText = mode; dim = dimmed; repaint(); }
    }
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && e.getNumberOfClicks() == 1 && onClick) onClick();
    }
private:
    juce::String noteText, modeText;
    bool dim = false;
};

// Ziehen = getrimmtes Sample als WAV in die DAW oder in den Finder
class DragPill : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DragPill (ScrapeProcessor& p) : processor (p) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
private:
    ScrapeProcessor& processor;
    bool dragStarted = false;
};

// Drei-Linien-Button oben rechts (Themes, Tastenbereich, INIT), wie bei den anderen Plugins
class MenuButton : public juce::Button
{
public:
    MenuButton() : juce::Button ("menu") {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

// Hinweis ueber der Wellenform: macOS liefert nur Stille, weil der DAW die Erlaubnis fehlt
class PermissionHint : public juce::Component
{
public:
    PermissionHint();
    void setAppName (const juce::String& n) { appName = n; repaint(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onOpen, onClose;
private:
    juce::String appName;
    juce::TextButton openButton { "OPEN SETTINGS" }, closeButton { "CLOSE" };
};

class ScrapeEditor : public juce::AudioProcessorEditor,
                     public juce::FileDragAndDropTarget,
                     private juce::ChangeListener,
                     private juce::Timer
{
    FrameOverlay frameOverlay;

public:
    explicit ScrapeEditor (ScrapeProcessor&);
    ~ScrapeEditor() override;

    bool keyPressed (const juce::KeyPress&) override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { waveform.setDragHover (true); }
    void fileDragExit (const juce::StringArray&) override             { waveform.setDragHover (false); }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void updateInfo();
    void showRootPicker();

    struct Module
    {
        juce::String title;
        juce::Colour colour;
        juce::Rectangle<int> bounds;
    };

    ScrapeProcessor& processor;
    ScrapeLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 500 };

    BrowserPanel browser;
    WaveformView waveform;

    RecButton recButton;
    juce::Label timeLabel, statusLabel;
    LevelBar levelBar;
    juce::TextButton sourceButton;         // Menue: TAP, PAGE oder Input-Kanalpaar
    MenuButton menuButton;
    void showMainMenu();
    void applyTheme();
    int shownTheme = -1, shownFirstKey = -1;
    void showSourceMenu();
    void updateSourceLabel();
    juce::TextButton playButton { "PLAY" };
    juce::ToggleButton normalizeButton { "NORMALIZE" };
    DragPill dragPill;

    // Header
    juce::TextButton clearButton { "CLEAR" }, trimButton { "TRIM" };
    juce::ToggleButton chromaticButton, polyButton, reverseButton { "REVERSE" }, loopButton { "LOOP" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> chromaticAtt, polyAtt, reverseAtt, loopAtt;
    RootPill rootPill;
    juce::TextButton sliceButton { "SLICE" };
    juce::TextButton browserButton { "BROWSER" };   // Browser auf- / zuklappen
    void applyBrowserState();
    SliceBar sliceBar;
    PermissionHint permissionHint;

    Knob kStart, kLength, kTranspose, kVelocity, kGain;
    Knob kAttack, kHold, kDecay, kRelease;
    bool wasRecording = false;
    Knob kPitchAmt, kPitchDecay, kTone, kLowCut, kHighCut;

    Module mRec, mPlay, mAmp, mPitch;
    juce::Rectangle<int> logoArea;
    int lastMenuSource = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScrapeEditor)
};
