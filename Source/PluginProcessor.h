#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>
#include "PitchDetector.h"
#include "Recorder.h"
#include "ProcessTap.h"
#include "InputCapture.h"
#include "Slicer.h"
#include "KeyRange.h"

namespace ParamIDs
{
    // Sample (Start/Length wie bei One Shooter: Length ist ein Anteil des Rests ab Start)
    inline constexpr const char* start      = "start";
    inline constexpr const char* length     = "length";
    inline constexpr const char* transpose  = "transpose";
    // Pitch-Envelope
    inline constexpr const char* pitchAmt   = "pitchAmt";
    inline constexpr const char* pitchDecay = "pitchDecay";
    // Amp-Envelope
    inline constexpr const char* attack     = "attack";
    inline constexpr const char* hold       = "hold";
    inline constexpr const char* decay      = "decay";
    inline constexpr const char* release    = "release";
    // Tone / Cuts
    inline constexpr const char* tone       = "tone";
    inline constexpr const char* lowCut     = "lowCut";
    inline constexpr const char* highCut    = "highCut";
    // Output
    inline constexpr const char* reverse    = "reverse";
    inline constexpr const char* loop       = "loop";
    inline constexpr const char* velocity   = "velocity";
    inline constexpr const char* gain       = "gain";
    inline constexpr const char* chromatic  = "chromatic";
    inline constexpr const char* poly       = "poly";
}

inline constexpr float releaseOffValue = 5000.0f;    // Release aus = One-Shot
inline constexpr float decayOffValue   = 10000.0f;   // Decay aus = Sample klingt bis zum Ende
inline constexpr float noPitch  = -1000.0f;          // kein Grundton bekannt
inline constexpr int   rootAuto = -1;                // automatisch erkennen
inline constexpr int   rootNone = -2;                // aus: C3 = Originalhoehe
inline constexpr int   rootC3   = 60;

enum class CaptureSource { tap = 0, page = 1, input = 2 };

struct SampleData
{
    juce::AudioBuffer<float> buffer;
    double sampleRate = 44100.0;
    juce::String name;
};

class ScrapeProcessor : public juce::AudioProcessor,
                        public juce::ChangeBroadcaster
{
public:
    ScrapeProcessor();
    ~ScrapeProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // Sample
    static bool isSupportedFile (const juce::File& file);
    bool loadSample (const juce::File& file, bool resetTrim);
    WaveformPeaks getPeaks() const;
    WaveformPeaks getPeaksRange (int s0, int s1, int bins) const;   // Min/Max fuer einen Ausschnitt (Zoom)
    juce::File getLoadedFile() const      { const juce::ScopedLock sl (peaksLock); return loadedFile; }
    void clearSample();
    void trimToRegion();          // schneidet das Sample dauerhaft auf Start/Length zu
    bool isTrimmed() const;       // true, wenn Start/Length den ganzen Take umfassen
    void initAll();               // INIT: Sample, Slices, Root und alle Regler zurueck. Theme, Fenster, Seite und Aufnahmequelle bleiben
    void say (const juce::String& s)      { resultStatus = s; }
    int theme = 0;                // siehe Theme.h
    bool hasSample() const                { return loadedNumSamples.load() > 0; }
    double getSampleSeconds() const       { return loadedNumSamples.load() / juce::jmax (1.0, loadedSampleRate.load()); }
    // Laenge des gewaehlten Ausschnitts in Sekunden
    double getRegionSeconds() const;

    // Ausschnitt (Trim) als WAV in den Export-Ordner schreiben, fuer Drag & Drop
    juce::File exportTrimmed();
    bool exportNormalize = true;

    static juce::File getRecordingsFolder();

    //==========================================================================
    // Aufnahme
    void startRecording();
    void stopRecording();
    bool isRecording() const              { return capturing; }
    Recorder& getRecorder()               { return recorder; }
    ProcessTap& getTap()                  { return tap; }
    CaptureSource getCaptureSource() const { return (CaptureSource) captureSource.load(); }
    void setCaptureSource (CaptureSource s);
    void setInputChoice (const juce::String& device, int firstChannel, int numChannels);   // schaltet auf INPUT
    juce::String getInputDevice() const   { return inputDevice; }
    int  getInputChannel() const          { return inputChannel; }
    int  getInputChannelCount() const     { return inputCount; }
    juce::String getStatusText() const;
    // true, wenn die Seite spielt, macOS aber nur Stille liefert: der DAW fehlt die Erlaubnis fuer Systemaudio
    bool isPermissionHintVisible() const  { return permissionHint; }
    void updatePermissionHint();          // regelmaessig aus dem Editor
    void dismissPermissionHint()          { permissionHint = false; }
    void setPageStatus (const juce::String& s) { pageStatus = s; }
    std::function<void (bool)> onArmPage;   // Editor schaltet das JavaScript der Seite scharf / aus

    //==========================================================================
    // Root-Note (Tonerkennung / manuell)
    PitchResult getDetectedPitch() const  { const juce::ScopedLock sl (peaksLock); return detected; }
    int    getRootOverride() const        { return rootOverride.load(); }
    void   setRootOverride (int midiOrMode);
    float  getEffectiveRoot() const       { return effectiveRoot.load(); }   // noPitch = keiner
    bool   isRootFromFileName() const     { return rootFromName.load(); }
    static int rootFromFileName (const juce::String& name);
    // Erkennt den Grundton neu, nur im gewaehlten Ausschnitt (nach dem Trimmen)
    void   redetectRoot();

    //==========================================================================
    // Slice-Mode: jede Taste ab keyRange.note() spielt einen Slice des Ausschnitts, in Originalhoehe
    bool  isSliceOn() const               { return sliceOn.load(); }
    void  setSliceOn (bool b)             { sliceOn = b; if (! b) selectedSlice = -1; updateSlices (true); sendChangeMessage(); }
    int   getSliceType() const            { return sliceType.load(); }       // 0 = Transienten, 1 = gleich lang
    void  setSliceType (int t)            { sliceType = t; updateSlices (true); }
    float getSliceSens() const            { return sliceSens.load(); }
    void  setSliceSens (float s)          { sliceSens = s; updateSlices (true); }
    int   getSliceCount() const           { return sliceCount.load(); }      // nur bei "gleich lang"
    void  setSliceCount (int c)           { sliceCount = juce::jlimit (2, Slicer::maxSlices, c); updateSlices (true); }
    int   getSliceFirstKey() const        { return keyRange.note(); }
    void  setSliceFirstKey (int k)        { keyRange.set (k); }
    KeyRange keyRange;                    // Taste von Slice 1 (Standard C1), Menue oben rechts
    int   getNumSlices() const            { return sliceNum.load(); }
    std::vector<int> getSliceBounds() const;   // absolute Samples: Starts und am Ende das Ende des Ausschnitts
    int   getSliceSerial() const          { return sliceSerial.load(); }
    // Marker zwischen den Slices (ohne den Start des Ausschnitts). hidden = ausgeschaltet, Slice verschmilzt mit dem davor.
    struct SliceMarker { int pos; bool hidden; };
    std::vector<SliceMarker> getSliceMarkers() const;
    void  toggleSliceMarker (int samplePos);    // schaltet den naechsten Marker an / aus
    int   getSelectedSlice() const        { return selectedSlice.load(); }
    void  selectSlice (int idx);                // -1 = keiner
    void  previewSlice (int idx)          { previewSliceReq = idx; }
    // Exportiert einen Slice (only >= 0) oder alle als einzelne WAVs: Name_01, Name_02 ...
    std::vector<juce::File> exportSlices (int only);
    // Neu berechnen, wenn sich Ausschnitt, Sample oder Einstellung geaendert haben (Message-Thread)
    void  updateSlices (bool force = false);

    int editorWidth = 1280, editorHeight = 780;
    bool browserCollapsed = false;

    //==========================================================================
    // Fuer den Editor
    void  triggerPreview()
    {
        const int sel = selectedSlice.load();
        if (sliceOn.load() && sel >= 0 && sel < sliceNum.load()) previewSliceReq = sel;
        else                                                     previewRequested = true;
    }
    void  stopPlayback()                  { stopRequested = true; }
    bool  isSounding() const              { return playPosition.load() >= 0.0f; }
    // Naechster steigender Nulldurchgang (neg -> pos) um pos, sonst pos selbst (Mono-Mix)
    int   snapToZeroCrossing (int pos, int radius) const;
    float getPlayPosition() const         { return playPosition.load(); }
    float getOutputPeak() const           { return outputPeak.load(); }

    juce::String lastUrl;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct Voice
    {
        bool   active = false;
        int    note = -1;
        float  noteOffset = 0.0f;   // Halbtoene relativ zur Root-Note (Chromatic)
        bool   sampleActive = false;
        double position = 0.0, endPosition = 0.0, baseIncrement = 1.0;
        bool   reversed = false;    // endPosition ist dann der Anfang der Region
        bool   looping = false;     // Region wiederholen bis Note-Off
        double position0 = 0.0;     // Startposition der Region (Loop-Laenge)
        int    envStage = 0;
        double envSamples = 0.0;
        float  envLevel = 0.0f;
        float  pitchEnv = 1.0f;
        float  velocityGain = 1.0f;
        bool   releasing = false;
        float  releaseGain = 1.0f;
        float  releaseCoeff = 1.0f;
        float  fadeGain = 1.0f;     // Choke
        float  fadeStep = 0.0f;
        bool   sliced = false;      // Slice-Stimme: kurzes Einblenden gegen Klicks
        double sinceStart = 0.0;
        juce::uint32 age = 0;
    };

    void startVoice (int note, int midiVelocity, const SampleData* s);
    void releaseVoices (int note);
    void renderVoices (juce::AudioBuffer<float>& out, int startSample, int numSamples, const SampleData* s);
    void processToneCut (juce::AudioBuffer<float>& buffer);
    void updateEffectiveRoot();
    juce::File writeWav (const juce::AudioBuffer<float>& buf, double sr, const juce::File& folder, const juce::String& name);
    void finishRecording();

    juce::AudioFormatManager formatManager;

    juce::SpinLock sampleLock;
    std::unique_ptr<SampleData> currentSample;

    mutable juce::CriticalSection peaksLock;
    WaveformPeaks peaks;
    juce::File loadedFile;
    PitchResult detected;

    static constexpr int maxVoices = 8;
    Voice voices[maxVoices];
    juce::uint32 voiceCounter = 0;
    double currentSampleRate = 44100.0;

    juce::SmoothedValue<float> gainSmoothed;
    float toneLp[2] {}, hp1[2] {}, hp2[2] {}, lp1[2] {}, lp2[2] {};
    struct Svf { bool on = false; float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, k = 1.41421f; };
    static Svf makeSvf (float fc, double sr);

    std::atomic<float> playPosition { -1.0f };
    std::atomic<float> outputPeak { 0.0f };
    std::atomic<bool>  previewRequested { false };
    std::atomic<bool>  stopRequested { false };
    std::atomic<int>   loadedNumSamples { 0 };
    std::atomic<double> loadedSampleRate { 44100.0 };
    std::atomic<int>   rootOverride { rootNone };   // Standard: C3, Tonerkennung nur auf Wunsch
    std::atomic<float> effectiveRoot { noPitch };
    std::atomic<bool>  rootFromName { false };

    std::atomic<bool>  sliceOn { false };
    std::atomic<int>   sliceType { 0 };
    std::atomic<float> sliceSens { 0.5f };
    std::atomic<int>   sliceCount { 8 };
    std::atomic<int>   sliceNum { 0 };
    std::atomic<int>   sliceSerial { 0 };
    std::atomic<int>   sampleSerial { 0 };
    std::atomic<int>   selectedSlice { -1 };
    std::atomic<int>   previewSliceReq { -1 };
    mutable juce::CriticalSection sliceLock;
    std::vector<int>   sliceCandidates;         // alle erkannten Marker (sliceLock)
    std::vector<int>   hiddenPositions;         // ausgeschaltete Marker (sliceLock)
    bool isHiddenPos (int pos) const;
    std::atomic<int>   sliceBoundsArr[Slicer::maxSlices + 1];
    std::vector<float> onsetRatio;              // peaksLock
    double sigStart = -1.0, sigLength = -1.0;
    int sigSample = -1, sigType = -1, sigCount = -1;
    float sigSens = -1.0f;
    bool sigOn = false;

    Recorder recorder;
    ProcessTap tap;
    InputCapture input;
    juce::String inputDevice;
    int inputChannel = 0, inputCount = 2;
    std::atomic<int> captureSource { (int) CaptureSource::tap };
    bool capturing = false;
    juce::String pageStatus, resultStatus;
    bool permissionHint = false, permissionHintShown = false;

    std::atomic<float>* p[18] {};
    enum P { pStart, pLength, pTranspose, pPitchAmt, pPitchDecay, pAttack, pHold, pDecay, pRelease,
             pTone, pLowCut, pHighCut, pVelocity, pGain, pChromatic, pPoly, pReverse, pLoop };
    float param (P i) const { return p[i]->load(); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScrapeProcessor)
};
