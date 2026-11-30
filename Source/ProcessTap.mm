#include "ProcessTap.h"
#include <juce_events/juce_events.h>

#if JUCE_MAC

#import <Foundation/Foundation.h>
#import <CoreAudio/CoreAudio.h>
#import <CoreAudio/AudioHardwareTapping.h>
#import <CoreAudio/CATapDescription.h>
#include <dlfcn.h>
#include <unistd.h>
#include <algorithm>
#include <vector>

namespace
{
    constexpr AudioObjectPropertyElement mainElement = 0;

    using ResponsibleFn = pid_t (*) (pid_t);

    ResponsibleFn responsibleFn()
    {
        static ResponsibleFn fn = (ResponsibleFn) dlsym (RTLD_DEFAULT, "responsibility_get_pid_responsible_for_pid");
        return fn;
    }

    juce::String fourCC (OSStatus s)
    {
        char c[5] = { (char) ((s >> 24) & 0xff), (char) ((s >> 16) & 0xff), (char) ((s >> 8) & 0xff), (char) (s & 0xff), 0 };
        bool printable = true;
        for (int i = 0; i < 4; ++i)
            printable = printable && c[i] >= 32 && c[i] < 127;
        return printable ? (juce::String ("'") + juce::String (juce::CharPointer_ASCII (c)) + "'") : juce::String ((int) s);
    }

    API_AVAILABLE (macos (14.2))
    std::vector<AudioObjectID> listProcessObjects()
    {
        AudioObjectPropertyAddress a { kAudioHardwarePropertyProcessObjectList, kAudioObjectPropertyScopeGlobal, mainElement };
        UInt32 size = 0;
        if (AudioObjectGetPropertyDataSize (kAudioObjectSystemObject, &a, 0, nullptr, &size) != noErr || size == 0)
            return {};
        std::vector<AudioObjectID> v (size / sizeof (AudioObjectID));
        if (AudioObjectGetPropertyData (kAudioObjectSystemObject, &a, 0, nullptr, &size, v.data()) != noErr)
            return {};
        v.resize (size / sizeof (AudioObjectID));
        return v;
    }

    API_AVAILABLE (macos (14.2))
    pid_t processPid (AudioObjectID o)
    {
        pid_t p = -1;
        UInt32 s = sizeof (p);
        AudioObjectPropertyAddress a { kAudioProcessPropertyPID, kAudioObjectPropertyScopeGlobal, mainElement };
        if (AudioObjectGetPropertyData (o, &a, 0, nullptr, &s, &p) != noErr)
            return -1;
        return p;
    }

    API_AVAILABLE (macos (14.2))
    bool processIsRunningOutput (AudioObjectID o)
    {
        UInt32 v = 0, s = sizeof (v);
        AudioObjectPropertyAddress a { kAudioProcessPropertyIsRunningOutput, kAudioObjectPropertyScopeGlobal, mainElement };
        return AudioObjectGetPropertyData (o, &a, 0, nullptr, &s, &v) == noErr && v != 0;
    }

    API_AVAILABLE (macos (14.2))
    NSString* processBundleID (AudioObjectID o)
    {
        CFStringRef c = nullptr;
        UInt32 s = sizeof (c);
        AudioObjectPropertyAddress a { kAudioProcessPropertyBundleID, kAudioObjectPropertyScopeGlobal, mainElement };
        if (AudioObjectGetPropertyData (o, &a, 0, nullptr, &s, &c) != noErr || c == nullptr)
            return @"";
        return (__bridge_transfer NSString*) c;
    }

    // WebKit-Prozesse (WebContent, GPU), die zu diesem Prozess gehoeren.
    // strict = nach Verantwortlichkeit zugeordnet, sonst alle WebKit-Prozesse, die gerade Ton ausgeben.
    API_AVAILABLE (macos (14.2))
    std::vector<AudioObjectID> findWebKitProcesses (bool& strict)
    {
        const pid_t me = getpid();
        const auto resp = responsibleFn();
        std::vector<AudioObjectID> mine, loose;

        for (auto o : listProcessObjects())
        {
            const pid_t p = processPid (o);
            if (p <= 0 || p == me)
                continue;
            NSString* b = processBundleID (o);
            if (! [b hasPrefix:@"com.apple.WebKit."])
                continue;
            if (resp != nullptr && resp (p) == me)
                mine.push_back (o);
            else if (processIsRunningOutput (o))
                loose.push_back (o);
        }

        strict = ! mine.empty();
        return strict ? mine : loose;
    }
}

//==============================================================================
struct ProcessTap::Impl : private juce::Timer
{
    Callback callback;
    juce::String status { "Idle" };

    AudioObjectID tapID = kAudioObjectUnknown;
    AudioObjectID aggID = kAudioObjectUnknown;
    AudioDeviceIOProcID ioProcID = nullptr;
    std::vector<AudioObjectID> tapped;
    AudioStreamBasicDescription fmt {};
    bool running = false;

    std::vector<float> scratchL, scratchR;

    ~Impl() override { stopAll(); }

    void startAll (Callback cb)
    {
        stopAll();
        callback = std::move (cb);
        scratchL.assign (16384, 0.0f);
        scratchR.assign (16384, 0.0f);
        running = true;
        status = "Waiting for page audio. Start playback in the browser.";
        startTimer (400);
        refresh();
    }

    void stopAll()
    {
        stopTimer();
        running = false;
        teardown();
        callback = nullptr;
    }

    void timerCallback() override { refresh(); }

    void refresh()
    {
        if (! running)
            return;
        if (@available (macOS 14.2, *))
        {
            bool strict = false;
            const auto procs = findWebKitProcesses (strict);
            if (procs.empty())
            {
                if (tapID == kAudioObjectUnknown)
                    status = "Waiting for page audio. Start playback in the browser.";
                return;
            }

            bool needRebuild = tapID == kAudioObjectUnknown;
            for (auto o : procs)
                if (std::find (tapped.begin(), tapped.end(), o) == tapped.end())
                    needRebuild = true;
            if (! needRebuild)
                return;

            juce::String err;
            if (buildTap (procs, err))
                status = juce::String (strict ? "Tapping page audio" : "Tapping WebKit audio (all apps)")
                         + " (" + juce::String ((int) procs.size()) + " process" + (procs.size() == 1 ? "" : "es") + ")";
            else
                status = "Tap failed: " + err;
        }
        else
            status = "System tap needs macOS 14.2 or newer";
    }

    API_AVAILABLE (macos (14.2))
    bool buildTap (const std::vector<AudioObjectID>& procs, juce::String& err)
    {
        teardown();

        NSMutableArray<NSNumber*>* list = [NSMutableArray array];
        for (auto o : procs)
            [list addObject:@ (o)];

        CATapDescription* desc = [[CATapDescription alloc] initStereoMixdownOfProcesses:list];
        NSUUID* tapUUID = [NSUUID UUID];
        desc.UUID = tapUUID;
        desc.privateTap = YES;
        desc.muteBehavior = CATapUnmuted;

        OSStatus st = AudioHardwareCreateProcessTap (desc, &tapID);
        if (st != noErr)
        {
            tapID = kAudioObjectUnknown;
            err = "AudioHardwareCreateProcessTap " + fourCC (st) + " (allow audio capture in System Settings > Privacy & Security)";
            return false;
        }

        // Format des Taps
        {
            UInt32 s = sizeof (fmt);
            AudioObjectPropertyAddress fa { kAudioTapPropertyFormat, kAudioObjectPropertyScopeGlobal, mainElement };
            if (AudioObjectGetPropertyData (tapID, &fa, 0, nullptr, &s, &fmt) != noErr || fmt.mSampleRate <= 0.0)
            {
                err = "tap format unavailable";
                teardown();
                return false;
            }
            if (! (fmt.mFormatFlags & kAudioFormatFlagIsFloat) || fmt.mBitsPerChannel != 32)
            {
                err = "unexpected tap format";
                teardown();
                return false;
            }
        }

        // Standard-Ausgabegeraet als Taktgeber des Aggregate Device
        CFStringRef outUID = nullptr;
        {
            AudioObjectID outDev = kAudioObjectUnknown;
            UInt32 s = sizeof (outDev);
            AudioObjectPropertyAddress da { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, mainElement };
            if (AudioObjectGetPropertyData (kAudioObjectSystemObject, &da, 0, nullptr, &s, &outDev) != noErr || outDev == kAudioObjectUnknown)
            {
                err = "no output device";
                teardown();
                return false;
            }
            UInt32 us = sizeof (outUID);
            AudioObjectPropertyAddress ua { kAudioDevicePropertyDeviceUID, kAudioObjectPropertyScopeGlobal, mainElement };
            if (AudioObjectGetPropertyData (outDev, &ua, 0, nullptr, &us, &outUID) != noErr || outUID == nullptr)
            {
                err = "output device UID unavailable";
                teardown();
                return false;
            }
        }
        NSString* outUIDString = (__bridge_transfer NSString*) outUID;

        NSDictionary* dict = @{
            @kAudioAggregateDeviceNameKey: @"Scrape Tap",
            @kAudioAggregateDeviceUIDKey: [[NSUUID UUID] UUIDString],
            @kAudioAggregateDeviceMainSubDeviceKey: outUIDString,
            @kAudioAggregateDeviceIsPrivateKey: @YES,
            @kAudioAggregateDeviceIsStackedKey: @NO,
            @kAudioAggregateDeviceTapAutoStartKey: @YES,
            @kAudioAggregateDeviceSubDeviceListKey: @[ @{ @kAudioSubDeviceUIDKey: outUIDString } ],
            @kAudioAggregateDeviceTapListKey: @[ @{ @kAudioSubTapDriftCompensationKey: @YES,
                                                    @kAudioSubTapUIDKey: [tapUUID UUIDString] } ]
        };

        st = AudioHardwareCreateAggregateDevice ((__bridge CFDictionaryRef) dict, &aggID);
        if (st != noErr)
        {
            aggID = kAudioObjectUnknown;
            err = "AudioHardwareCreateAggregateDevice " + fourCC (st);
            teardown();
            return false;
        }

        const bool interleaved = ! (fmt.mFormatFlags & kAudioFormatFlagIsNonInterleaved);
        const UInt32 channels = fmt.mChannelsPerFrame;
        const double rate = fmt.mSampleRate;
        auto* self = this;

        st = AudioDeviceCreateIOProcIDWithBlock (&ioProcID, aggID, nullptr,
            ^(const AudioTimeStamp*, const AudioBufferList* in, const AudioTimeStamp*, AudioBufferList*, const AudioTimeStamp*)
            {
                if (in == nullptr || in->mNumberBuffers == 0 || self->callback == nullptr)
                    return;

                if (interleaved)
                {
                    const auto& b = in->mBuffers[0];
                    const UInt32 ch = juce::jmax ((UInt32) 1, juce::jmin (b.mNumberChannels, channels));
                    const auto* d = static_cast<const float*> (b.mData);
                    const int frames = (int) (b.mDataByteSize / (sizeof (float) * b.mNumberChannels));
                    for (int done = 0; done < frames;)
                    {
                        const int n = juce::jmin (16384, frames - done);
                        for (int i = 0; i < n; ++i)
                        {
                            const float* f = d + (size_t) (done + i) * b.mNumberChannels;
                            self->scratchL[(size_t) i] = f[0];
                            self->scratchR[(size_t) i] = ch > 1 ? f[1] : f[0];
                        }
                        self->callback (self->scratchL.data(), self->scratchR.data(), n, rate);
                        done += n;
                    }
                }
                else
                {
                    const auto* l = static_cast<const float*> (in->mBuffers[0].mData);
                    const auto* r = in->mNumberBuffers > 1 ? static_cast<const float*> (in->mBuffers[1].mData) : l;
                    const int frames = (int) (in->mBuffers[0].mDataByteSize / sizeof (float));
                    self->callback (l, r, frames, rate);
                }
            });

        if (st != noErr)
        {
            ioProcID = nullptr;
            err = "AudioDeviceCreateIOProcIDWithBlock " + fourCC (st);
            teardown();
            return false;
        }

        st = AudioDeviceStart (aggID, ioProcID);
        if (st != noErr)
        {
            err = "AudioDeviceStart " + fourCC (st);
            teardown();
            return false;
        }

        tapped = procs;
        return true;
    }

    void teardown()
    {
        if (@available (macOS 14.2, *))
        {
            if (aggID != kAudioObjectUnknown)
            {
                if (ioProcID != nullptr)
                {
                    AudioDeviceStop (aggID, ioProcID);
                    AudioDeviceDestroyIOProcID (aggID, ioProcID);
                }
                AudioHardwareDestroyAggregateDevice (aggID);
            }
            if (tapID != kAudioObjectUnknown)
                AudioHardwareDestroyProcessTap (tapID);
        }
        ioProcID = nullptr;
        aggID = kAudioObjectUnknown;
        tapID = kAudioObjectUnknown;
        tapped.clear();
    }
};

ProcessTap::ProcessTap() : impl (std::make_unique<Impl>()) {}
ProcessTap::~ProcessTap() = default;

bool ProcessTap::isSupported()
{
    if (@available (macOS 14.2, *))
        return true;
    return false;
}

void ProcessTap::start (Callback cb)
{
    if (! isSupported())
    {
        impl->status = "System tap needs macOS 14.2 or newer";
        return;
    }
    impl->startAll (std::move (cb));
}

void ProcessTap::stop()
{
    impl->stopAll();
    impl->status = "Idle";
}

bool ProcessTap::isActive() const { return impl->tapID != kAudioObjectUnknown; }
juce::String ProcessTap::getStatus() const { return impl->status; }

#endif
