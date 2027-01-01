#pragma once

#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>

// Der eingebaute Browser: Adressleiste, Navigation, Seitenliste und die Web-Ansicht.
// Reicht den Ton im PAGE-Modus an den Recorder des Prozessors weiter.
class BrowserPanel : public juce::Component
{
public:
    explicit BrowserPanel (ScrapeProcessor& p);
    ~BrowserPanel() override;

    void resized() override;
    void paint (juce::Graphics&) override;
    void lookAndFeelChanged() override;

    void armPage (bool on);
    void pauseMedia();      // haelt Video und Audio der Seite an
    void goTo (const juce::String& urlOrSearch);
    juce::String getCurrentUrl() const { return currentUrl; }

private:
    class View;
    void urlChanged (const juce::String& url);
    void onAudioEvent (const juce::var& v);
    void onStatusEvent (const juce::var& v);

    ScrapeProcessor& processor;
    std::unique_ptr<View> view;
    juce::TextButton backButton { "<" }, forwardButton { ">" }, reloadButton { "R" };
    juce::TextEditor address;
    juce::ComboBox sites;
    juce::String currentUrl;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrowserPanel)
};
