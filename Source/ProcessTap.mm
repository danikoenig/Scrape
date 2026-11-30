#include "ProcessTap.h"
#include <juce_events/juce_events.h>

#if JUCE_MAC

#import <Foundation/Foundation.h>
#import <CoreAudio/CoreAudio.h>
#import <CoreAudio/AudioHardwareTapping.h>
#import <CoreAudio/CATapDescription.h>
#import <AppKit/AppKit.h>
#include <dlfcn.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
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

    API_AVAILABLE (macos (14.2))
    AudioObjectID translatePid (pid_t pid)
    {
        AudioObjectPropertyAddress a { kAudioHardwarePropertyTranslatePIDToProcessObject, kAudioObjectPropertyScopeGlobal, mainElement };
        AudioObjectID o = kAudioObjectUnknown;
        UInt32 s = sizeof (o);
        if (AudioObjectGetPropertyData (kAudioObjectSystemObject, &a, sizeof (pid), &pid, &s, &o) != noErr)
            return kAudioObjectUnknown;
        return o;
    }

    // Alle Audio-Prozesse eines Programms (Hauptprozess und Helfer, z.B. Chrome-Audio-Dienst)
    API_AVAILABLE (macos (14.2))
    std::vector<AudioObjectID> findAppProcesses (const juce::String& bundleID)
    {
        std::vector<AudioObjectID> found;
        if (bundleID.isEmpty())
            return found;
        NSString* nsb = [NSString stringWithUTF8String:bundleID.toRawUTF8()];
        std::vector<pid_t> appPids;
        for (NSRunningApplication* a in [NSRunningApplication runningApplicationsWithBundleIdentifier:nsb])
            appPids.push_back (a.processIdentifier);

        const pid_t me = getpid();
        const auto resp = responsibleFn();
        for (auto o : listProcessObjects())
        {
            const pid_t p = processPid (o);
            if (p <= 0 || p == me)
                continue;
            NSString* b = processBundleID (o);
            bool match = [b isEqualToString:nsb] || [b hasPrefix:[nsb stringByAppendingString:@"."]]
                         || std::find (appPids.begin(), appPids.end(), p) != appPids.end();
            if (! match && resp != nullptr)
                match = std::find (appPids.begin(), appPids.end(), resp (p)) != appPids.end();
            if (match)
                found.push_back (o);
        }
        return found;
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
        if (! strict)
            return loose;

        // Gibt keiner unserer WebKit-Prozesse Ton aus, aber ein anderer WebKit-Prozess schon (z.B. der gemeinsame
        // GPU-Prozess), wird dieser dazugenommen.
        bool anyMineOutputs = false;
        for (auto o : mine)
            anyMineOutputs = anyMineOutputs || processIsRunningOutput (o);
        if (! anyMineOutputs)
            for (auto o : loose)
                mine.push_back (o);
        return mine;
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
    ProcessTap::Target target = ProcessTap::Target::browser;
    juce::String appBundle, appName;
    AudioStreamBasicDescription fmt {};
    bool running = false;

    std::vector<float> scratchL, scratchR;
    std::atomic<int> layoutBuffers { 0 }, layoutChannels { 0 }, chosenStart { -1 };
    std::atomic<int> bufCh[8];
    std::atomic<float> bufPeak[8];
    juce::String procInfo;
    float candEnergy[8] {};
    int curCand = -1;

    ~Impl() override { stopAll(); }

    void startAll (Callback cb)
    {
        stopAll();
        callback = std::move (cb);
        scratchL.assign (16384, 0.0f);
        scratchR.assign (16384, 0.0f);
        running = true;
        status = target == ProcessTap::Target::browser ? "Waiting for page audio. Start playback in the browser."
               : target == ProcessTap::Target::system ? "Starting system audio capture"
               : "Waiting for " + appName + " audio. Start playback in the app.";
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
            if (target == ProcessTap::Target::system)
            {
                if (tapID != kAudioObjectUnknown)
                    return;
                juce::String err;
                status = buildTap ({}, err, true) ? juce::String ("Tapping system audio (all apps except this host)")
                                                  : "Tap failed: " + err;
                return;
            }

            bool strict = false;
            const auto procs = target == ProcessTap::Target::app ? findAppProcesses (appBundle) : findWebKitProcesses (strict);
            if (procs.empty())
            {
                if (tapID == kAudioObjectUnknown)
                    status = target == ProcessTap::Target::app ? "Waiting for " + appName + " audio. Start playback in the app."
                                                               : juce::String ("Waiting for page audio. Start playback in the browser.");
                return;
            }

            bool needRebuild = tapID == kAudioObjectUnknown;
            for (auto o : procs)
                if (std::find (tapped.begin(), tapped.end(), o) == tapped.end())
                    needRebuild = true;
            if (! needRebuild)
                return;

            juce::String err;
            if (buildTap (procs, err, false))
                status = (target == ProcessTap::Target::app ? "Tapping " + appName
                                                            : juce::String (strict ? "Tapping page audio" : "Tapping WebKit audio (all apps)"))
                         + " (" + juce::String ((int) procs.size()) + " process" + (procs.size() == 1 ? "" : "es") + ")";
            else
                status = "Tap failed: " + err;
        }
        else
            status = "System tap needs macOS 14.2 or newer";
    }

    API_AVAILABLE (macos (14.2))
    bool buildTap (const std::vector<AudioObjectID>& procs, juce::String& err, bool global)
    {
        layoutBuffers = 0;
        layoutChannels = 0;
        chosenStart = -1;
        for (auto& b : bufCh) b = 0;
        for (auto& b : bufPeak) b = 0.0f;
        for (auto& e : candEnergy) e = 0.0f;
        curCand = -1;
        teardown();

        NSMutableArray<NSNumber*>* list = [NSMutableArray array];
        for (auto o : procs)
            [list addObject:@ (o)];

        CATapDescription* desc = nil;
        if (global)
        {
            // Ganzer Systemton, ausser dem Prozess dieser Host-App (sonst hoert man die DAW mit)
            const AudioObjectID mine = translatePid (getpid());
            NSMutableArray<NSNumber*>* excl = [NSMutableArray array];
            if (mine != kAudioObjectUnknown)
                [excl addObject:@ (mine)];
            desc = [[CATapDescription alloc] initStereoGlobalTapButExcludeProcesses:excl];
        }
        else
            desc = [[CATapDescription alloc] initStereoMixdownOfProcesses:list];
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

        const double rate = fmt.mSampleRate;
        auto* self = this;

        st = AudioDeviceCreateIOProcIDWithBlock (&ioProcID, aggID, nullptr,
            ^(const AudioTimeStamp*, const AudioBufferList* in, const AudioTimeStamp*, AudioBufferList*, const AudioTimeStamp*)
            {
                if (in == nullptr || in->mNumberBuffers == 0 || self->callback == nullptr)
                    return;

                // Das Aggregate Device kann neben dem Tap auch die Eingaenge des Ausgabegeraets enthalten
                // (z.B. ein Audio-Interface mit 20 Eingaengen). Wo der Tap steht, ist nicht garantiert:
                // Hat genau ein Puffer 2 Kanaele, ist das der Tap. Sonst werden das erste und das letzte
                // Kanalpaar als Kandidaten gemessen, und das Paar mit dem Signal gewinnt.
                UInt32 total = 0;
                int frames = 0x7fffffff;
                UInt32 twoStart[8];
                int count2 = 0;
                for (UInt32 b = 0; b < in->mNumberBuffers; ++b)
                {
                    const auto& ab = in->mBuffers[b];
                    if (ab.mNumberChannels == 0 || ab.mData == nullptr)
                        return;
                    if (b < 8)
                        self->bufCh[b] = (int) ab.mNumberChannels;
                    if (ab.mNumberChannels == 2 && count2 < 8)
                        twoStart[count2++] = total;
                    total += ab.mNumberChannels;
                    frames = juce::jmin (frames, (int) (ab.mDataByteSize / (sizeof (float) * ab.mNumberChannels)));
                }
                for (UInt32 b = 0; b < in->mNumberBuffers && b < 8; ++b)
                {
                    const auto& ab = in->mBuffers[b];
                    const float* d = static_cast<const float*> (ab.mData);
                    const int cnt = frames * (int) ab.mNumberChannels;
                    float pk = self->bufPeak[b].load();
                    for (int i = 0; i < cnt; ++i)
                        pk = juce::jmax (pk, std::abs (d[i]));
                    self->bufPeak[b] = pk;
                }
                self->layoutBuffers = (int) in->mNumberBuffers;
                self->layoutChannels = (int) total;
                if (total == 0 || frames <= 0)
                    return;

                UInt32 cands[8];
                int numCands = 0;
                if (count2 == 1 && in->mNumberBuffers > 1)
                    cands[numCands++] = twoStart[0];
                else if (count2 > 1)
                    for (int i = count2 - 1; i >= 0; --i)
                        cands[numCands++] = twoStart[i];
                else if (total > 2)
                {
                    cands[numCands++] = total - 2;
                    cands[numCands++] = 0;
                }
                else
                    cands[numCands++] = 0;

                auto locate = [in] (UInt32 c, const float*& base, UInt32& stride)
                {
                    UInt32 acc = 0;
                    for (UInt32 b = 0; b < in->mNumberBuffers; ++b)
                    {
                        const auto& ab = in->mBuffers[b];
                        if (c < acc + ab.mNumberChannels)
                        {
                            base = static_cast<const float*> (ab.mData) + (c - acc);
                            stride = ab.mNumberChannels;
                            return;
                        }
                        acc += ab.mNumberChannels;
                    }
                };

                // Pegel jedes Kandidaten messen (Spitze, mit langsamem Abfall), nur bei mehreren Kandidaten
                if (numCands > 1)
                {
                    for (int k = 0; k < numCands; ++k)
                    {
                        const float *bl = nullptr, *br = nullptr;
                        UInt32 sl = 1, sr = 1;
                        locate (cands[k], bl, sl);
                        locate (cands[k] + 1 < total ? cands[k] + 1 : cands[k], br, sr);
                        float pk = 0.0f;
                        if (bl != nullptr && br != nullptr)
                            for (int i = 0; i < frames; ++i)
                                pk = juce::jmax (pk, std::abs (bl[(size_t) i * sl]), std::abs (br[(size_t) i * sr]));
                        self->candEnergy[k] = juce::jmax (pk, self->candEnergy[k] * 0.98f);
                    }
                    if (self->curCand < 0 || self->curCand >= numCands)
                        self->curCand = 0;
                    int best = 0;
                    for (int k = 1; k < numCands; ++k)
                        if (self->candEnergy[k] > self->candEnergy[best])
                            best = k;
                    if (best != self->curCand && self->candEnergy[best] > 1.0e-4f
                        && self->candEnergy[best] > self->candEnergy[self->curCand] * 4.0f)
                        self->curCand = best;
                }
                else
                    self->curCand = 0;

                const UInt32 cL = cands[self->curCand];
                const UInt32 cR = cL + 1 < total ? cL + 1 : cL;
                self->chosenStart = (int) cL;
                const float *baseL = nullptr, *baseR = nullptr;
                UInt32 strideL = 1, strideR = 1;
                locate (cL, baseL, strideL);
                locate (cR, baseR, strideR);
                if (baseL == nullptr || baseR == nullptr)
                    return;

                for (int done = 0; done < frames;)
                {
                    const int n = juce::jmin (16384, frames - done);
                    for (int i = 0; i < n; ++i)
                    {
                        self->scratchL[(size_t) i] = baseL[(size_t) (done + i) * strideL];
                        self->scratchR[(size_t) i] = baseR[(size_t) (done + i) * strideR];
                    }
                    self->callback (self->scratchL.data(), self->scratchR.data(), n, rate);
                    done += n;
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

void ProcessTap::setTarget (Target t, const juce::String& appBundleID, const juce::String& appName)
{
    impl->target = t;
    impl->appBundle = appBundleID;
    impl->appName = appName.isNotEmpty() ? appName : appBundleID;
}

std::vector<ProcessTap::App> ProcessTap::listApps()
{
    std::vector<App> out;
    const pid_t me = getpid();
    for (NSRunningApplication* a in [[NSWorkspace sharedWorkspace] runningApplications])
    {
        if (a.activationPolicy != NSApplicationActivationPolicyRegular || a.bundleIdentifier == nil || a.processIdentifier == me)
            continue;
        App app;
        app.bundleID = juce::String::fromUTF8 ([a.bundleIdentifier UTF8String]);
        app.name = a.localizedName != nil ? juce::String::fromUTF8 ([a.localizedName UTF8String]) : app.bundleID;
        if (app.bundleID == "com.apple.finder")
            continue;
        if (@available (macOS 14.2, *))
            for (auto o : findAppProcesses (app.bundleID))
                app.playing = app.playing || processIsRunningOutput (o);
        out.push_back (app);
    }
    std::stable_sort (out.begin(), out.end(), [] (const App& x, const App& y)
    {
        if (x.playing != y.playing) return x.playing;
        return x.name.compareIgnoreCase (y.name) < 0;
    });
    return out;
}

void ProcessTap::stop()
{
    impl->stopAll();
    impl->status = "Idle";
}

bool ProcessTap::isActive() const { return impl->tapID != kAudioObjectUnknown; }
juce::String ProcessTap::getStatus() const
{
    auto s = impl->status;
    if (impl->layoutChannels.load() > 0)
    {
        juce::String layout;
        for (int b = 0; b < juce::jmin (8, impl->layoutBuffers.load()); ++b)
            layout += (b > 0 ? "+" : "") + juce::String (impl->bufCh[b].load());
        juce::String lv;
        for (int b = 0; b < juce::jmin (8, impl->layoutBuffers.load()); ++b)
            lv += (b > 0 ? " / " : "") + (impl->bufPeak[b].load() < 1.0e-6f ? juce::String ("silent")
                                                                              : juce::String (20.0f * std::log10 (impl->bufPeak[b].load()), 0) + " dB");
        s += " [in: " + layout + " ch, using " + juce::String (impl->chosenStart.load() + 1) + "/" + juce::String (impl->chosenStart.load() + 2)
             + ", levels " + lv + "]";
    }
    return s;
}

#endif
