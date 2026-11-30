#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <functional>
#include <memory>
#include <vector>

// Nimmt von einem Audio-Eingang auf (z.B. dem Loopback-Kanalpaar eines Interfaces). Das Plugin gibt davon nichts aus.
class InputCapture : private juce::AudioIODeviceCallback
{
public:
    using Callback = std::function<void (const float* left, const float* right, int numFrames, double sampleRate)>;

    struct DeviceInfo
    {
        juce::String name;
        juce::StringArray channelNames;
    };

    InputCapture() = default;
    ~InputCapture() override { stop(); }

    static std::vector<DeviceInfo> listInputs();

    // firstChannel ist 0-basiert, numChannels 1 (Mono) oder 2 (Stereopaar)
    bool start (const juce::String& deviceName, int firstChannel, int numChannels, Callback cb);
    void stop();
    bool isActive() const { return device != nullptr; }
    juce::String getStatus() const { return status; }

private:
    void audioDeviceAboutToStart (juce::AudioIODevice* d) override;
    void audioDeviceStopped() override {}
    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                           int numSamples, const juce::AudioIODeviceCallbackContext&) override;

    juce::OwnedArray<juce::AudioIODeviceType> types;
    std::unique_ptr<juce::AudioIODevice> device;
    Callback callback;
    int channels = 2;
    double rate = 44100.0;
    juce::String status { "Idle" };
};
