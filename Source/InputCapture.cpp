#include "InputCapture.h"

namespace
{
    juce::AudioIODeviceType* firstType (juce::OwnedArray<juce::AudioIODeviceType>& types)
    {
        juce::AudioDeviceManager dm;
        dm.createAudioDeviceTypes (types);
        if (types.isEmpty())
            return nullptr;
        types[0]->scanForDevices();
        return types[0];
    }
}

std::vector<InputCapture::DeviceInfo> InputCapture::listInputs()
{
    std::vector<DeviceInfo> out;
    juce::OwnedArray<juce::AudioIODeviceType> types;
    auto* type = firstType (types);
    if (type == nullptr)
        return out;

    for (auto& name : type->getDeviceNames (true))
        if (std::unique_ptr<juce::AudioIODevice> d { type->createDevice ({}, name) })
            if (d->getInputChannelNames().size() > 0)
                out.push_back ({ name, d->getInputChannelNames() });
    return out;
}

bool InputCapture::start (const juce::String& deviceName, int firstChannel, int numChannels, Callback cb)
{
    stop();
    callback = std::move (cb);
    channels = juce::jlimit (1, 2, numChannels);

    auto* type = firstType (types);
    if (type == nullptr)
    {
        status = "No audio device system available";
        return false;
    }

    device.reset (type->createDevice ({}, deviceName));
    if (device == nullptr)
    {
        status = "Input device not found: " + deviceName;
        return false;
    }

    const int available = device->getInputChannelNames().size();
    if (firstChannel < 0 || firstChannel + channels > available)
    {
        status = deviceName + " has no channel " + juce::String (firstChannel + 1);
        device.reset();
        return false;
    }

    juce::BigInteger in;
    in.setBit (firstChannel);
    if (channels == 2)
        in.setBit (firstChannel + 1);

    // Aktuelle Rate und Puffergroesse beibehalten, damit das Geraet der DAW nicht umgestellt wird
    const auto err = device->open (in, juce::BigInteger(), device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
    if (err.isNotEmpty())
    {
        status = "Could not open " + deviceName + ": " + err + " (allow microphone access for your DAW)";
        device.reset();
        return false;
    }

    device->start (this);
    const auto chName = [&] (int c) { return juce::String (c + 1); };
    status = "Input " + deviceName + " " + chName (firstChannel) + (channels == 2 ? "/" + chName (firstChannel + 1) : juce::String());
    return true;
}

void InputCapture::stop()
{
    if (device != nullptr)
    {
        device->stop();
        device->close();
        device.reset();
    }
    callback = nullptr;
    status = "Idle";
}

void InputCapture::audioDeviceAboutToStart (juce::AudioIODevice* d)
{
    rate = d->getCurrentSampleRate();
}

void InputCapture::audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                                     int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    for (int c = 0; c < numOut; ++c)
        if (out[c] != nullptr)
            juce::FloatVectorOperations::clear (out[c], numSamples);

    if (numIn < 1 || in[0] == nullptr || callback == nullptr)
        return;
    const float* l = in[0];
    const float* r = (channels == 2 && numIn > 1 && in[1] != nullptr) ? in[1] : l;
    callback (l, r, numSamples, rate);
}
