#pragma once

#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

// Waveform mit Start/End-Markern (Trim), Zeitleiste und Playhead.
// Zeigt waehrend der Aufnahme live den Verlauf.
class WaveformView : public juce::Component
{
public:
    explicit WaveformView (ScrapeProcessor& p);

    void setPeaks (WaveformPeaks newPeaks);       // fertiges Sample
    void setLive (WaveformPeaks livePeaks);       // laufende Aufnahme
    void setRecording (bool r);
    void refresh();
    void setDragHover (bool b) { dragHover = b; repaint(); }
    void setView (float start, float span);       // sichtbarer Ausschnitt (Zoom), Bruchteile des Samples

    // Wird nach dem Loslassen eines Markers aufgerufen (Tonerkennung neu starten)
    std::function<void()> onTrimChanged;

    void paint (juce::Graphics&) override;
    void resized() override { waveCache = {}; updateZoomPeaks(); }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float scaleFactor) override;

private:
    enum class Drag { none, start, end, scroll };

    float startFrac() const;
    float endFrac() const;
    juce::Rectangle<float> waveArea() const;
    float xForFrac (float f) const;
    float fracForX (float x) const;
    Drag hitTestMarker (float x) const;
    void setParam (const char* id, float value);
    bool zoomed() const { return viewSpan < 0.9999f; }
    void zoomAt (float x, float factor);
    void updateZoomPeaks();

    const WaveformPeaks& shown() const { return recording ? live : peaks; }

    ScrapeProcessor& processor;
    WaveformPeaks peaks, live;
    bool recording = false;
    juce::Path waveCache, waveStroke;
    float waveScale = 1.0f;
    Drag dragging = Drag::none;
    bool dragHover = false;
    float lastPlayPos = -1.0f, lastStart = -1.0f, lastEnd = -1.0f;
    int lastSliceSerial = -1;

    // Zoom: sichtbarer Ausschnitt als Bruchteil des ganzen Samples
    float viewStart = 0.0f, viewSpan = 1.0f;
    WaveformPeaks zoomPk;
    float grabOffset = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformView)
};
