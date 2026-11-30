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

// Root-Note-Anzeige: Klick = Menue, Doppelklick = eintippen
class RootPill : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onClick, onDoubleClick;
    void set (const juce::String& note, const juce::String& mode, bool dimmed)
    {
        if (note != noteText || mode != modeText || dimmed != dim) { noteText = note; modeText = mode; dim = dimmed; repaint(); }
    }
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && e.getNumberOfClicks() == 1 && onClick) onClick();
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { if (onDoubleClick) onDoubleClick(); }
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

class ScrapeEditor : public juce::AudioProcessorEditor,
                     public juce::FileDragAndDropTarget,
                     private juce::ChangeListener,
                     private juce::Timer
{
    FrameOverlay frameOverlay;

public:
    explicit ScrapeEditor (ScrapeProcessor&);
    ~ScrapeEditor() override;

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
    void showRootMenu();
    void showRootEditor();
    void applyRootText();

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
    void showSourceMenu();
    void updateSourceLabel();
    juce::TextButton playButton { "PLAY" };
    juce::ToggleButton normalizeButton { "NORMALIZE EXPORT" };
    DragPill dragPill;

    // Header
    juce::TextButton clearButton { "CLEAR" }, trimButton { "TRIM" };
    juce::ToggleButton chromaticButton, polyButton, reverseButton { "REVERSE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> chromaticAtt, polyAtt, reverseAtt;
    RootPill rootPill;
    std::unique_ptr<juce::TextEditor> rootEditor;

    Knob kStart, kLength, kTranspose, kVelocity, kGain;
    Knob kAttack, kHold, kDecay, kRelease;
    Knob kPitchAmt, kPitchDecay, kTone, kLowCut, kHighCut;

    Module mRec, mPlay, mAmp, mPitch;
    juce::Rectangle<int> logoArea, rootBounds;
    int lastMenuSource = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScrapeEditor)
};
