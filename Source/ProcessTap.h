#pragma once

#include <juce_core/juce_core.h>
#include <functional>
#include <memory>
#include <vector>

// Nimmt den Ton der Web-Seite direkt vom System ab (Core Audio Process Tap, macOS 14.2+).
// Es werden nur die WebKit-Prozesse dieses Plugins bzw. dieser App abgegriffen, nicht das ganze System.
class ProcessTap
{
public:
    using Callback = std::function<void (const float* left, const float* right, int numFrames, double sampleRate)>;

    ProcessTap();
    ~ProcessTap();

    static bool isSupported();

    // Was abgegriffen wird: der Browser dieses Plugins, der ganze Systemton (ohne die Host-App)
    // oder ein einzelnes Programm (z.B. Chrome, Spotify)
    enum class Target { browser, system, app };
    void setTarget (Target t, const juce::String& appBundleID = {}, const juce::String& appName = {});

    struct App { juce::String name, bundleID; bool playing = false; };
    static std::vector<App> listApps();   // laufende Programme, die gerade Ton ausgeben, zuerst

    // Message-Thread. Wartet selbst, bis die Seite Ton abspielt, und baut den Tap dann auf.
    void start (Callback cb);
    void stop();

    bool isActive() const;
    juce::String getStatus() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
