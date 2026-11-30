#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <functional>
#include <vector>

// Peaks fuer die Waveform-Anzeige
struct WaveformPeaks
{
    std::vector<float> mins, maxs;
    int numSourceSamples = 0;
    bool perSample = false;      // Zoom: ein Wert pro Sample (mins == maxs)
    double sampleRate = 44100.0;
    juce::String name;
    bool isEmpty() const { return mins.empty(); }
};

// Sammelt Audio aus beliebigen Threads (Process Tap, Seiten-Capture) und liefert es als Buffer.
// push() ist thread-sicher (ein Schreiber), der Rest laeuft im Message-Thread.
class Recorder : private juce::Timer
{
public:
    Recorder();
    ~Recorder() override;

    static constexpr double maxSeconds = 120.0;

    void begin();
    // Beendet die Aufnahme. false, wenn nichts aufgenommen wurde.
    bool end (juce::AudioBuffer<float>& out, double& sampleRate);
    void cancel();

    // Von jedem Thread. Wechselt die Quellrate mitten drin, wird auf die erste Rate umgerechnet.
    void push (const float* left, const float* right, int numFrames, double sourceRate);

    bool   isRecording() const     { return recording.load(); }
    double getSeconds() const      { return seconds.load(); }
    float  getLevel() const        { return level.load(); }
    // Sekunden seit dem letzten hoerbaren Signal (fuer den Hinweis "Quelle liefert Stille")
    double getSilentSeconds() const { return silentSeconds.load(); }
    bool   gotAnyAudio() const      { return anyAudio.load(); }

    // Live-Waveform der laufenden Aufnahme (Message-Thread)
    WaveformPeaks getLivePeaks (int numBins) const;

    std::function<void()> onLimitReached;   // Message-Thread

private:
    void timerCallback() override;
    void drain();

    static constexpr int fifoSize = 1 << 20;   // Frames (rund 21 s bei 48 kHz)
    juce::AbstractFifo fifo { fifoSize };
    std::vector<float> fifoL, fifoR;

    std::vector<float> accL, accR;   // nur Message-Thread
    std::atomic<bool>   recording { false };
    std::atomic<double> rate { 0.0 };
    std::atomic<double> seconds { 0.0 };
    std::atomic<float>  level { 0.0f };
    std::atomic<double> silentSeconds { 0.0 };
    std::atomic<bool>   anyAudio { false };
    std::atomic<int>    overflowed { 0 };

    // Resampler fuer abweichende Quellraten
    juce::LagrangeInterpolator resL, resR;
    std::vector<float> tmpL, tmpR;
    double lastSourceRate = 0.0;
};
