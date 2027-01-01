#pragma once

#include <juce_core/juce_core.h>
#include <functional>
#include <memory>

// Nimmt den Ton der Web-Seite direkt vom System ab (Core Audio Process Tap, macOS 14.2+).
// Es werden nur die WebKit-Prozesse dieses Plugins bzw. dieser App abgegriffen, nicht das ganze System.
class ProcessTap
{
public:
    using Callback = std::function<void (const float* left, const float* right, int numFrames, double sampleRate)>;

    ProcessTap();
    ~ProcessTap();

    static bool isSupported();

    // Message-Thread. Wartet selbst, bis die Seite Ton abspielt, und baut den Tap dann auf.
    void start (Callback cb);
    void stop();

    bool isActive() const;
    juce::String getStatus() const;

    // Sekunden, in denen die abgegriffene Seite seit start() wirklich Ton ausgegeben hat
    double getPagePlayingSeconds() const;

    // Die App, der macOS die Aufnahme erlauben muss (die DAW, nicht das Plugin), z.B. "Ableton Live 12 Suite"
    static juce::String getHostAppName();
    // Systemeinstellungen > Datenschutz & Sicherheit > Aufnahme von Bildschirm & Systemaudio
    static void openPrivacySettings();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
