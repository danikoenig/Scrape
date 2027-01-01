#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    constexpr int   numPeakBins  = 2048;
    constexpr float chokeFadeMs  = 4.0f;
    constexpr float envFloor     = 0.001f;   // -60 dB
    constexpr double maxLoadSeconds = 120.0;
    constexpr double detectSeconds  = 8.0;   // Tonerkennung schaut nur auf die ersten Sekunden des Ausschnitts

    inline float hermite (float xm1, float x0, float x1, float x2, float t)
    {
        const float c0 = x0;
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }

    inline float decayCoeff (double timeMs, double sampleRate)
    {
        const double n = juce::jmax (1.0, timeMs * 0.001 * sampleRate);
        return (float) std::exp (std::log ((double) envFloor) / n);
    }
}

ScrapeProcessor::ScrapeProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    formatManager.registerBasicFormats();

    const char* ids[] = { ParamIDs::start, ParamIDs::length, ParamIDs::transpose, ParamIDs::pitchAmt,
                          ParamIDs::pitchDecay, ParamIDs::attack, ParamIDs::hold, ParamIDs::decay,
                          ParamIDs::release, ParamIDs::tone, ParamIDs::lowCut, ParamIDs::highCut,
                          ParamIDs::velocity, ParamIDs::gain, ParamIDs::chromatic, ParamIDs::poly, ParamIDs::reverse, ParamIDs::loop };
    for (int i = 0; i < 18; ++i)
    {
        p[i] = apvts.getRawParameterValue (ids[i]);
        jassert (p[i] != nullptr);
    }

    for (auto& b : sliceBoundsArr)
        b = 0;

    recorder.onLimitReached = [this] { stopRecording(); };
}

ScrapeProcessor::~ScrapeProcessor()
{
    tap.stop();
    recorder.cancel();
}

juce::AudioProcessorValueTreeState::ParameterLayout ScrapeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto pct = [] (float v, int) { return String (v * 100.0f, 1) + " %"; };
    auto ms  = [] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " s" : (v < 10.0f ? String (v, 1) : String (roundToInt (v))) + " ms"; };
    auto st  = [] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1) + " st"; };
    auto db  = [] (float v, int) { return String (v, 1) + " dB"; };

    auto addFloat = [&] (const char* id, const char* name, NormalisableRange<float> r, float def,
                         std::function<String (float, int)> fn)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                        AudioParameterFloatAttributes().withStringFromValueFunction (std::move (fn))));
    };

    addFloat (ParamIDs::start,      "Start",       { 0.0f, 1.0f }, 0.0f, pct);
    addFloat (ParamIDs::length,     "Length",      { 0.001f, 1.0f }, 1.0f, pct);
    addFloat (ParamIDs::transpose,  "Transpose",   { -48.0f, 48.0f, 0.01f }, 0.0f, st);

    addFloat (ParamIDs::pitchAmt,   "Pitch Amount", { -48.0f, 48.0f, 0.01f }, 0.0f, st);
    addFloat (ParamIDs::pitchDecay, "Pitch Decay",  { 1.0f, 2000.0f, 0.0f, 0.3f }, 60.0f, ms);

    addFloat (ParamIDs::attack,     "Attack",      { 0.0f, 2000.0f, 0.0f, 0.35f }, 0.0f, ms);
    addFloat (ParamIDs::hold,       "Hold",        { 0.0f, 10000.0f, 0.0f, 0.35f }, 0.0f, ms);
    addFloat (ParamIDs::decay,      "Decay",       { 5.0f, decayOffValue, 0.0f, 0.3f }, decayOffValue,
              [] (float v, int) { return v >= decayOffValue - 0.5f ? String ("Off") : (v >= 1000.0f ? String (v / 1000.0f, 2) + " s" : String (roundToInt (v)) + " ms"); });
    addFloat (ParamIDs::release,    "Release",     { 5.0f, releaseOffValue, 0.0f, 0.35f }, releaseOffValue,
              [] (float v, int) { return v >= releaseOffValue - 0.5f ? String ("Off") : (v >= 1000.0f ? String (v / 1000.0f, 2) + " s" : String (roundToInt (v)) + " ms"); });

    addFloat (ParamIDs::tone, "Tone", { -1.0f, 1.0f }, 0.0f,
              [] (float v, int) { return std::abs (v) < 0.005f ? String ("0") : (v > 0 ? "+" : "") + String (roundToInt (v * 100.0f)); });
    auto hz = [] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (roundToInt (v)) + " Hz"; };
    addFloat (ParamIDs::lowCut,  "Low Cut",  { 20.0f, 20000.0f, 0.0f, 0.25f }, 20.0f,
              [hz] (float v, int i) { return v <= 20.5f ? String ("Off") : hz (v, i); });
    addFloat (ParamIDs::highCut, "High Cut", { 20.0f, 20000.0f, 0.0f, 0.25f }, 20000.0f,
              [hz] (float v, int i) { return v >= 19999.0f ? String ("Off") : hz (v, i); });

    addFloat (ParamIDs::velocity,   "Velocity",    { 0.0f, 1.0f }, 0.5f, pct);
    addFloat (ParamIDs::gain,       "Gain",        { -36.0f, 12.0f, 0.1f }, 0.0f, db);

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::chromatic, 1 }, "Chromatic", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::poly, 1 }, "Poly", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::reverse, 1 }, "Reverse", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::loop, 1 }, "Loop", false));

    return layout;
}

bool ScrapeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void ScrapeProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    gainSmoothed.reset (sampleRate, 0.02);
    gainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (param (pGain)));
    for (auto& v : voices)
        v.active = false;
}

//==============================================================================
// Sample laden
bool ScrapeProcessor::isSupportedFile (const juce::File& file)
{
    return file.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a;caf");
}

juce::File ScrapeProcessor::getRecordingsFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Scrape");
}

bool ScrapeProcessor::loadSample (const juce::File& file, bool resetTrim)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;

    const auto maxLen = (juce::int64) (reader->sampleRate * maxLoadSeconds);
    const int numSamples = (int) juce::jmin (reader->lengthInSamples, maxLen);
    const int numChannels = (int) juce::jlimit (1u, 2u, reader->numChannels);

    auto data = std::make_unique<SampleData>();
    data->buffer.setSize (numChannels, numSamples);
    reader->read (&data->buffer, 0, numSamples, 0, true, numChannels > 1);
    data->sampleRate = reader->sampleRate;
    data->name = file.getFileNameWithoutExtension();

    WaveformPeaks newPeaks;
    newPeaks.mins.resize (numPeakBins);
    newPeaks.maxs.resize (numPeakBins);
    newPeaks.numSourceSamples = numSamples;
    newPeaks.sampleRate = reader->sampleRate;
    newPeaks.name = data->name;

    for (int b = 0; b < numPeakBins; ++b)
    {
        const int s0 = (int) ((juce::int64) b * numSamples / numPeakBins);
        const int s1 = juce::jmin (numSamples, juce::jmax (s0 + 1, (int) ((juce::int64) (b + 1) * numSamples / numPeakBins)));
        float mn = 0.0f, mx = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto r = data->buffer.findMinMax (ch, s0, s1 - s0);
            mn = juce::jmin (mn, r.getStart());
            mx = juce::jmax (mx, r.getEnd());
        }
        newPeaks.mins[(size_t) b] = mn;
        newPeaks.maxs[(size_t) b] = mx;
    }

    if (resetTrim)
    {
        for (auto* id : { ParamIDs::start, ParamIDs::length })
            if (auto* prm = apvts.getParameter (id))
                prm->setValueNotifyingHost (prm->getDefaultValue());
    }

    // Grundton: Tonart im Dateinamen hat Vorrang (nur bei geladenen Dateien), sonst Tonerkennung auf dem Ausschnitt
    PitchResult det;
    bool fromName = false;
    if (const int nameRoot = rootFromFileName (data->name); nameRoot >= 0)
    {
        det.tonal = true;
        det.midi = (float) nameRoot;
        det.confidence = 1.0f;
        fromName = true;
    }
    else
    {
        const double sr = data->sampleRate;
        const int n = data->buffer.getNumSamples();
        const double s = (double) param (pStart) * n;
        const int i0 = juce::jlimit (0, n - 1, (int) s);
        const int i1 = juce::jlimit (i0 + 1, n, (int) (s + (double) param (pLength) * (n - s)));
        const int len = juce::jmin (i1 - i0, (int) (sr * detectSeconds));
        juce::AudioBuffer<float> region (data->buffer.getNumChannels(), len);
        for (int ch = 0; ch < region.getNumChannels(); ++ch)
            region.copyFrom (ch, 0, data->buffer, ch, i0, len);
        det = PitchDetector::detect (region, sr);
    }

    auto newOnsets = Slicer::analyse (data->buffer);

    std::unique_ptr<SampleData> old;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        old = std::move (currentSample);
        currentSample = std::move (data);
        for (auto& v : voices)
            v.active = false;
    }
    old.reset();

    loadedNumSamples = numSamples;
    loadedSampleRate = reader->sampleRate;

    {
        const juce::ScopedLock sl (peaksLock);
        peaks = std::move (newPeaks);
        loadedFile = file;
        detected = det;
        onsetRatio = std::move (newOnsets);
    }
    ++sampleSerial;
    {
        const juce::ScopedLock sl (sliceLock);
        hiddenPositions.clear();
    }
    selectedSlice = -1;
    rootFromName = fromName;
    rootOverride = fromName ? rootAuto : rootNone;
    updateEffectiveRoot();
    updateSlices (true);

    sendChangeMessage();
    return true;
}

bool ScrapeProcessor::isTrimmed() const
{
    return param (pStart) > 0.0005f || param (pLength) < 0.9995f;
}

void ScrapeProcessor::trimToRegion()
{
    if (capturing || ! hasSample() || ! isTrimmed())
        return;

    juce::AudioBuffer<float> region;
    double sr = 44100.0;
    juce::String name = "Scrape";
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        if (currentSample == nullptr)
            return;
        const auto& b = currentSample->buffer;
        sr = currentSample->sampleRate;
        name = juce::File (currentSample->name).getFileNameWithoutExtension();
        const int n = b.getNumSamples();
        const double s = (double) param (pStart) * n;
        const int i0 = juce::jlimit (0, n - 1, (int) s);
        const int i1 = juce::jlimit (i0 + 1, n, (int) (s + (double) param (pLength) * (n - s)));
        region.setSize (b.getNumChannels(), i1 - i0);
        for (int ch = 0; ch < region.getNumChannels(); ++ch)
            region.copyFrom (ch, 0, b, ch, i0, i1 - i0);
    }

    // Aus "Scrape_..._trim" wird kein "_trim_trim"
    if (name.endsWith ("_trim"))
        name = name.dropLastCharacters (5);
    const auto file = writeWav (region, sr, getRecordingsFolder(), name + "_trim");
    if (file.existsAsFile() && loadSample (file, true))
        resultStatus = "Trimmed to " + juce::String ((double) region.getNumSamples() / sr, 2) + " s";
}

void ScrapeProcessor::clearSample()
{
    if (capturing)
        return;

    std::unique_ptr<SampleData> old;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        old = std::move (currentSample);
        for (auto& v : voices)
            v.active = false;
    }
    old.reset();

    loadedNumSamples = 0;
    {
        const juce::ScopedLock sl (peaksLock);
        peaks = {};
        loadedFile = juce::File();
        detected = {};
        onsetRatio.clear();
    }
    {
        const juce::ScopedLock sl (sliceLock);
        hiddenPositions.clear();
    }
    selectedSlice = -1;
    ++sampleSerial;
    updateSlices (true);
    for (auto* id : { ParamIDs::start, ParamIDs::length })
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->getDefaultValue());

    rootFromName = false;
    rootOverride = rootNone;
    resultStatus = {};
    updateEffectiveRoot();
    sendChangeMessage();
}

void ScrapeProcessor::initAll()
{
    if (capturing)
        return;
    stopPlayback();
    sliceOn = false;
    sliceType = 0;
    sliceSens = 0.5f;
    sliceCount = 8;
    exportNormalize = true;
    keyRange.set (KeyRange::readDefault());
    permissionHint = false;
    for (auto* prm : getParameters())
        prm->setValueNotifyingHost (prm->getDefaultValue());
    clearSample();
    resultStatus = "Everything is back to start. Your recordings are still in ~/Music/Scrape.";
    sendChangeMessage();
}

WaveformPeaks ScrapeProcessor::getPeaks() const
{
    const juce::ScopedLock sl (peaksLock);
    return peaks;
}

int ScrapeProcessor::snapToZeroCrossing (int pos, int radius) const
{
    const juce::SpinLock::ScopedLockType sl (sampleLock);
    if (currentSample == nullptr)
        return pos;
    const auto& b = currentSample->buffer;
    const int n = b.getNumSamples(), nch = b.getNumChannels();
    auto mix = [&] (int k)
    {
        k = juce::jlimit (0, n - 1, k);
        float v = 0.0f;
        for (int ch = 0; ch < nch; ++ch)
            v += b.getSample (ch, k);
        return v / (float) juce::jmax (1, nch);
    };
    auto rising = [&] (int k) { return k > 0 && k < n && mix (k - 1) < 0.0f && mix (k) >= 0.0f; };
    pos = juce::jlimit (0, n - 1, pos);
    for (int d = 0; d <= radius; ++d)
    {
        if (rising (pos + d)) return pos + d;
        if (d > 0 && rising (pos - d)) return pos - d;
    }
    return pos;
}

WaveformPeaks ScrapeProcessor::getPeaksRange (int s0, int s1, int bins) const
{
    WaveformPeaks p;
    const juce::SpinLock::ScopedLockType sl (sampleLock);
    if (currentSample == nullptr)
        return p;
    const auto& b = currentSample->buffer;
    const int n = b.getNumSamples();
    s0 = juce::jlimit (0, juce::jmax (0, n - 1), s0);
    s1 = juce::jlimit (s0 + 1, n, s1);
    bins = juce::jlimit (2, juce::jmax (2, s1 - s0), bins);
    p.mins.assign ((size_t) bins, 0.0f);
    p.maxs.assign ((size_t) bins, 0.0f);
    p.numSourceSamples = n;
    p.sampleRate = currentSample->sampleRate;
    if (bins >= s1 - s0)
    {
        // Stark gezoomt: echte Sample-Werte (Mono-Mix), damit die Kurve fein bleibt
        p.perSample = true;
        for (int i = 0; i < bins; ++i)
        {
            float v = 0.0f;
            for (int ch = 0; ch < b.getNumChannels(); ++ch)
                v += b.getSample (ch, s0 + i);
            v /= (float) juce::jmax (1, b.getNumChannels());
            p.mins[(size_t) i] = p.maxs[(size_t) i] = v;
        }
        return p;
    }
    for (int i = 0; i < bins; ++i)
    {
        const int a = s0 + (int) ((juce::int64) i * (s1 - s0) / bins);
        const int e = juce::jmax (a + 1, s0 + (int) ((juce::int64) (i + 1) * (s1 - s0) / bins));
        float lo = 0.0f, hi = 0.0f;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            const float* d = b.getReadPointer (ch);
            for (int k = a; k < juce::jmin (e, n); ++k)
            {
                lo = juce::jmin (lo, d[k]);
                hi = juce::jmax (hi, d[k]);
            }
        }
        p.mins[(size_t) i] = lo;
        p.maxs[(size_t) i] = hi;
    }
    return p;
}

double ScrapeProcessor::getRegionSeconds() const
{
    const double total = getSampleSeconds();
    const double s = param (pStart);
    return (total - s * total) * (double) param (pLength);
}

void ScrapeProcessor::redetectRoot()
{
    juce::AudioBuffer<float> region;
    double sr = 44100.0;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        if (currentSample == nullptr)
            return;
        const auto& b = currentSample->buffer;
        sr = currentSample->sampleRate;
        const int n = b.getNumSamples();
        const double s = (double) param (pStart) * n;
        const int i0 = juce::jlimit (0, n - 1, (int) s);
        const int i1 = juce::jlimit (i0 + 1, n, (int) (s + (double) param (pLength) * (n - s)));
        const int len = juce::jmin (i1 - i0, (int) (sr * detectSeconds));
        region.setSize (b.getNumChannels(), len);
        for (int ch = 0; ch < region.getNumChannels(); ++ch)
            region.copyFrom (ch, 0, b, ch, i0, len);
    }

    const auto det = PitchDetector::detect (region, sr);
    {
        const juce::ScopedLock sl (peaksLock);
        detected = det;
    }
    rootFromName = false;
    updateEffectiveRoot();
    sendChangeMessage();
}

//==============================================================================
// Slices
std::vector<int> ScrapeProcessor::getSliceBounds() const
{
    std::vector<int> out;
    const int num = sliceNum.load();
    for (int i = 0; i <= num && i <= Slicer::maxSlices; ++i)
        out.push_back (sliceBoundsArr[i].load());
    return out;
}

void ScrapeProcessor::updateSlices (bool force)
{
    const bool on = sliceOn.load();
    const int type = sliceType.load(), count = sliceCount.load(), serial = sampleSerial.load();
    const float sens = sliceSens.load();
    const double st = param (pStart), len = param (pLength);

    if (! force && on == sigOn && type == sigType && count == sigCount && serial == sigSample
        && sens == sigSens && st == sigStart && len == sigLength)
        return;
    sigOn = on; sigType = type; sigCount = count; sigSample = serial; sigSens = sens; sigStart = st; sigLength = len;

    const int n = loadedNumSamples.load();
    if (! on || n <= 0)
    {
        sliceNum = 0;
        ++sliceSerial;
        return;
    }

    const double s = st * n;
    const int i0 = juce::jlimit (0, n - 1, (int) s);
    const int i1 = juce::jlimit (i0 + 1, n, (int) (s + len * (n - s)));

    std::vector<int> starts;
    if (type == 1)
    {
        starts = Slicer::equalParts (i0, i1, count);
        const juce::ScopedLock sl (sliceLock);
        sliceCandidates.clear();
    }
    else
    {
        std::vector<float> ratio;
        {
            const juce::ScopedLock sl (peaksLock);
            ratio = onsetRatio;
        }
        const auto all = Slicer::pickTransients (ratio, i0, i1, loadedSampleRate.load(), sens);
        const juce::ScopedLock sl (sliceLock);
        sliceCandidates.assign (all.begin() + 1, all.end());
        starts.push_back (i0);
        for (size_t i = 1; i < all.size(); ++i)
            if (! isHiddenPos (all[i]))
                starts.push_back (all[i]);
    }

    const int num = juce::jmin ((int) starts.size(), Slicer::maxSlices);
    for (int i = 0; i < num; ++i)
        sliceBoundsArr[i] = starts[(size_t) i];
    sliceBoundsArr[num] = i1;
    sliceNum = num;
    if (selectedSlice.load() >= num)
        selectedSlice = -1;
    ++sliceSerial;
}

bool ScrapeProcessor::isHiddenPos (int pos) const
{
    for (int h : hiddenPositions)
        if (std::abs (h - pos) <= Slicer::hop * 3)
            return true;
    return false;
}

std::vector<ScrapeProcessor::SliceMarker> ScrapeProcessor::getSliceMarkers() const
{
    std::vector<SliceMarker> out;
    const juce::ScopedLock sl (sliceLock);
    for (int c : sliceCandidates)
        out.push_back ({ c, isHiddenPos (c) });
    return out;
}

void ScrapeProcessor::toggleSliceMarker (int samplePos)
{
    {
        const juce::ScopedLock sl (sliceLock);
        int best = -1, bestDist = 0x7fffffff;
        for (int c : sliceCandidates)
            if (std::abs (c - samplePos) < bestDist) { bestDist = std::abs (c - samplePos); best = c; }
        if (best < 0)
            return;
        if (isHiddenPos (best))
            hiddenPositions.erase (std::remove_if (hiddenPositions.begin(), hiddenPositions.end(),
                                                   [best] (int h) { return std::abs (h - best) <= Slicer::hop * 3; }),
                                   hiddenPositions.end());
        else
            hiddenPositions.push_back (best);
    }
    updateSlices (true);
}

void ScrapeProcessor::selectSlice (int idx)
{
    selectedSlice = (idx >= 0 && idx < sliceNum.load()) ? idx : -1;
    ++sliceSerial;
}

std::vector<juce::File> ScrapeProcessor::exportSlices (int only)
{
    std::vector<juce::File> files;
    const auto bounds = getSliceBounds();
    const int num = (int) bounds.size() - 1;
    if (num <= 0)
        return files;

    juce::String name = "Scrape";
    double sr = 44100.0;
    std::vector<juce::AudioBuffer<float>> parts;
    std::vector<int> index;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        if (currentSample == nullptr)
            return files;
        const auto& b = currentSample->buffer;
        sr = currentSample->sampleRate;
        name = currentSample->name;
        const int n = b.getNumSamples();
        for (int i = 0; i < num; ++i)
        {
            if (only >= 0 && i != only)
                continue;
            const int a0 = juce::jlimit (0, n - 1, bounds[(size_t) i]);
            const int a1 = juce::jlimit (a0 + 1, n, bounds[(size_t) i + 1]);
            juce::AudioBuffer<float> part (b.getNumChannels(), a1 - a0);
            for (int ch = 0; ch < part.getNumChannels(); ++ch)
                part.copyFrom (ch, 0, b, ch, a0, a1 - a0);
            parts.push_back (std::move (part));
            index.push_back (i);
        }
    }

    const auto folder = getRecordingsFolder().getChildFile ("Export");
    for (size_t k = 0; k < parts.size(); ++k)
    {
        auto& part = parts[k];
        const int fade = juce::jmin (part.getNumSamples() / 2, (int) (sr * 0.003));
        if (fade > 1)
        {
            part.applyGainRamp (0, fade, 0.0f, 1.0f);
            part.applyGainRamp (part.getNumSamples() - fade, fade, 1.0f, 0.0f);
        }
        if (exportNormalize)
        {
            const float peak = part.getMagnitude (0, part.getNumSamples());
            if (peak > 1.0e-5f)
                part.applyGain (juce::Decibels::decibelsToGain (-1.0f) / peak);
        }
        const auto f = writeWav (part, sr, folder, name + "_" + juce::String (index[k] + 1).paddedLeft ('0', 2));
        if (f.existsAsFile())
            files.push_back (f);
    }
    return files;
}

//==============================================================================
// Root-Note
int ScrapeProcessor::rootFromFileName (const juce::String& name)
{
    // Tokens wie "Dm", "G", "C#m", "Ebmaj", "F#min" (nicht das erste Wort, das ist meist der Pack-Name)
    auto tokens = juce::StringArray::fromTokens (name, "_- .()[]", "");
    tokens.removeEmptyStrings();
    for (int i = tokens.size() - 1; i >= 1; --i)
    {
        const auto t = tokens[i];
        if (t.length() >= 2 && t.length() <= 4 && t.containsAnyOf ("0123456789"))
            if (const int withOct = PitchDetector::parseNoteName (t); withOct >= 0)   // z. B. "C3", "F#2"
                return withOct;
        const auto letter = juce::CharacterFunctions::toUpperCase (t[0]);
        if (letter < 'A' || letter > 'G')
            continue;
        auto rest = t.substring (1);
        int acc = 0;
        if (rest.startsWith ("#") || rest.startsWith (juce::String::fromUTF8 ("\xe2\x99\xaf"))) { acc = 1; rest = rest.fromFirstOccurrenceOf (rest.substring (0, 1), false, false); }
        else if (rest.startsWith ("b") && ! rest.startsWithIgnoreCase ("bass")) { acc = -1; rest = rest.substring (1); }
        const auto r = rest.toLowerCase();
        const bool isKey = r.isEmpty() || r == "m" || r == "min" || r == "minor" || r == "maj" || r == "major" || r == "dur" || r == "moll";
        if (! isKey || (t[0] != letter && r.isEmpty()))   // einzelnes kleines "a" o.ae. ignorieren
            continue;
        static const int pcs[] = { 9, 11, 0, 2, 4, 5, 7 };   // A B C D E F G
        const int pc = (pcs[letter - 'A'] + acc + 12) % 12;
        return 60 + pc;   // Oktave 3 (C3 = 60)
    }
    return -1;
}

void ScrapeProcessor::setRootOverride (int midiOrMode)
{
    rootOverride = midiOrMode;
    updateEffectiveRoot();
    sendChangeMessage();
}

void ScrapeProcessor::updateEffectiveRoot()
{
    const int ov = rootOverride.load();
    float root = noPitch;
    if (ov >= 0)
        root = (float) ov;
    else if (ov == rootAuto)
    {
        const juce::ScopedLock sl (peaksLock);
        // Echter Grundton des Samples (inkl. Cents), damit die passende Taste die Originalhoehe spielt
        if (detected.tonal)
            root = juce::jlimit (0.0f, 127.0f, detected.midi);
    }
    effectiveRoot = root;
}

//==============================================================================
// Aufnahme
void ScrapeProcessor::setCaptureSource (CaptureSource s)
{
    captureSource = (int) s;
    permissionHint = false;
    sendChangeMessage();
}

void ScrapeProcessor::setInputChoice (const juce::String& device, int firstChannel, int numChannels)
{
    inputDevice = device;
    inputChannel = firstChannel;
    inputCount = numChannels;
    captureSource = (int) CaptureSource::input;
    permissionHint = false;
    sendChangeMessage();
}

void ScrapeProcessor::startRecording()
{
    if (capturing)
        return;

    capturing = true;
    permissionHint = false;
    permissionHintShown = false;
    resultStatus = {};
    pageStatus = {};
    recorder.begin();

    if (getCaptureSource() == CaptureSource::input)
    {
        if (! input.start (inputDevice, inputChannel, inputCount,
                           [this] (const float* l, const float* r, int n, double sr) { recorder.push (l, r, n, sr); }))
        {
            resultStatus = input.getStatus();
            recorder.cancel();
            capturing = false;
            sendChangeMessage();
            return;
        }
    }
    else if (getCaptureSource() == CaptureSource::tap)
    {
        tap.start ([this] (const float* l, const float* r, int n, double sr) { recorder.push (l, r, n, sr); });
    }
    else if (onArmPage)
        onArmPage (true);

    sendChangeMessage();
}

void ScrapeProcessor::updatePermissionHint()
{
    if (! capturing || getCaptureSource() != CaptureSource::tap)
        return;
    if (recorder.gotAnyAudio())
        permissionHint = false;
    else if (tap.getPagePlayingSeconds() >= 2.0 && recorder.getSeconds() >= 2.0 && ! permissionHintShown)
    {
        permissionHint = true;
        permissionHintShown = true;   // pro Aufnahme nur einmal, damit CLOSE wirkt
    }
}

void ScrapeProcessor::stopRecording()
{
    if (! capturing)
        return;
    capturing = false;

    tap.stop();
    input.stop();
    if (onArmPage)
        onArmPage (false);

    finishRecording();
    sendChangeMessage();
}

void ScrapeProcessor::finishRecording()
{
    juce::AudioBuffer<float> buf;
    double sr = 0.0;
    const bool got = recorder.end (buf, sr);

    if (! got)
    {
        resultStatus = recorder.gotAnyAudio() ? "Recording too short"
                                              : "Nothing recorded. Start playback in the page first, or try the other source.";
        return;
    }

    // Nur digitale Stille: nicht speichern und das vorhandene Sample nicht ersetzen
    if (buf.getMagnitude (0, buf.getNumSamples()) < 1.0e-6f)
    {
        resultStatus = permissionHint ? "Nothing recorded: macOS blocks the sound."
                                      : "Nothing recorded: the take was silent.";
        return;
    }

    // Web-Audio liefert manchmal nur einen Kanal. Ist eine Seite ueber den ganzen Take exakt still, wird der andere Kanal kopiert.
    if (buf.getNumChannels() == 2)
    {
        const int len = buf.getNumSamples();
        const float pl = buf.getMagnitude (0, 0, len), pr = buf.getMagnitude (1, 0, len);
        if (pl > 0.0005f && pr < 1.0e-6f)      buf.copyFrom (1, 0, buf, 0, 0, len);
        else if (pr > 0.0005f && pl < 1.0e-6f) buf.copyFrom (0, 0, buf, 1, 0, len);
    }

    // Jede Aufnahme auf -1 dBFS Spitze bringen: leise Quellen (Loopback, Browser-Lautstaerke) klingen sonst viel leiser als alles andere
    {
        const float pk = buf.getMagnitude (0, buf.getNumSamples());
        if (pk > 1.0e-4f)
            buf.applyGain (juce::Decibels::decibelsToGain (-1.0f) / pk);
    }

    const auto folder = getRecordingsFolder();
    const auto name = "Scrape_" + juce::Time::getCurrentTime().formatted ("%Y-%m-%d_%H-%M-%S");
    const auto file = writeWav (buf, sr, folder, name);
    if (! file.existsAsFile())
    {
        resultStatus = "Could not save the recording to " + folder.getFullPathName();
        return;
    }

    if (loadSample (file, true))
        resultStatus = "Recorded " + juce::String ((double) buf.getNumSamples() / sr, 1) + " s. Trim it and play it on the keys.";
    else
        resultStatus = "Could not load the recording";
}

juce::String ScrapeProcessor::getStatusText() const
{
    if (capturing)
    {
        juce::String s = getCaptureSource() == CaptureSource::input ? input.getStatus()
                       : getCaptureSource() == CaptureSource::tap ? tap.getStatus()
                       : (pageStatus.isNotEmpty() ? pageStatus : juce::String ("Capturing page audio"));
        if (permissionHint)
            return "macOS blocks the sound. Press REC to stop, then follow the steps below.";
        if (recorder.getSeconds() > 2.0 && ! recorder.gotAnyAudio())
            s += getCaptureSource() == CaptureSource::input ? ". No signal yet: is the page playing and routed to this input?"
                                                            : ". No browser sound yet. Is the page playing? If it stays silent, pick an audio input in the source menu "
                                                              "(a loopback, or the line-in the browser sound is routed to).";
        else if (recorder.getSeconds() > 2.0 && recorder.getSilentSeconds() > 3.0)
            s += ". Silence for " + juce::String ((int) recorder.getSilentSeconds()) + " s";
        return s;
    }
    if (keyRange.isLearning())
        return "Play the key for slice 1 on your keyboard.";
    return resultStatus;
}

juce::File ScrapeProcessor::writeWav (const juce::AudioBuffer<float>& buf, double sr, const juce::File& folder, const juce::String& name)
{
    if (! folder.createDirectory().wasOk())
        return {};

    const auto file = folder.getNonexistentChildFile (name, ".wav", false);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> os (file.createOutputStream());
    if (os == nullptr)
        return {};
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (os.get(), sr, (unsigned int) buf.getNumChannels(), 24, {}, 0));
    if (writer == nullptr)
        return {};
    os.release();   // gehoert jetzt dem Writer
    writer->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
    writer.reset();
    return file;
}

juce::File ScrapeProcessor::exportTrimmed()
{
    juce::AudioBuffer<float> region;
    double sr = 44100.0;
    juce::String name = "Scrape";
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        if (currentSample == nullptr)
            return {};
        const auto& b = currentSample->buffer;
        sr = currentSample->sampleRate;
        name = currentSample->name;
        const int n = b.getNumSamples();
        const double s = (double) param (pStart) * n;
        const int i0 = juce::jlimit (0, n - 1, (int) s);
        const int i1 = juce::jlimit (i0 + 1, n, (int) (s + (double) param (pLength) * (n - s)));
        region.setSize (b.getNumChannels(), i1 - i0);
        for (int ch = 0; ch < region.getNumChannels(); ++ch)
            region.copyFrom (ch, 0, b, ch, i0, i1 - i0);
    }

    // Kurze Fades gegen Klicks an den Schnittkanten
    const int fade = juce::jmin (region.getNumSamples() / 2, (int) (sr * 0.003));
    if (fade > 1)
    {
        region.applyGainRamp (0, fade, 0.0f, 1.0f);
        region.applyGainRamp (region.getNumSamples() - fade, fade, 1.0f, 0.0f);
    }

    if (exportNormalize)
    {
        const float peak = region.getMagnitude (0, region.getNumSamples());
        if (peak > 1.0e-5f)
            region.applyGain (juce::Decibels::decibelsToGain (-1.0f) / peak);
    }

    return writeWav (region, sr, getRecordingsFolder().getChildFile ("Export"), name + "_trim");
}

//==============================================================================
ScrapeProcessor::Svf ScrapeProcessor::makeSvf (float fc, double sr)
{
    Svf f;
    f.on = true;
    const float g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (10.0f, (float) (sr * 0.45), fc) / (float) sr);
    f.k = 1.41421f;   // Q 0.707
    f.a1 = 1.0f / (1.0f + g * (g + f.k));
    f.a2 = g * f.a1;
    f.a3 = g * f.a2;
    return f;
}

void ScrapeProcessor::processToneCut (juce::AudioBuffer<float>& buffer)
{
    const double sr = currentSampleRate;
    const float tone = param (pTone);
    const bool toneOn = std::abs (tone) > 0.005f;
    const float toneCoeff = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 900.0f / (float) sr);
    const float toneLow = 1.0f - 0.8f * tone, toneHigh = 1.0f + 0.8f * tone;
    Svf hp, lp;
    if (param (pLowCut) > 20.5f)     hp = makeSvf (param (pLowCut), sr);
    if (param (pHighCut) < 19999.0f) lp = makeSvf (param (pHighCut), sr);

    if (! toneOn && ! hp.on && ! lp.on)
    {
        for (int ch = 0; ch < 2; ++ch) { toneLp[ch] = hp1[ch] = hp2[ch] = lp1[ch] = lp2[ch] = 0.0f; }
        return;
    }

    auto svf = [] (const Svf& f, float x, float& ic1, float& ic2, bool high)
    {
        const float v3 = x - ic2;
        const float v1 = f.a1 * ic1 + f.a2 * v3;
        const float v2 = ic2 + f.a2 * ic1 + f.a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return high ? x - f.k * v1 - v2 : v2;
    };

    const int numCh = juce::jmin (2, buffer.getNumChannels());
    for (int ch = 0; ch < numCh; ++ch)
    {
        auto* d = buffer.getWritePointer (ch);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            float x = d[i];
            if (toneOn)
            {
                toneLp[ch] += toneCoeff * (x - toneLp[ch]);
                x = toneLp[ch] * toneLow + (x - toneLp[ch]) * toneHigh;
            }
            if (hp.on) x = svf (hp, x, hp1[ch], hp2[ch], true);
            if (lp.on) x = svf (lp, x, lp1[ch], lp2[ch], false);
            d[i] = x;
        }
    }
}

//==============================================================================
void ScrapeProcessor::startVoice (int note, int midiVelocity, const SampleData* s)
{
    // Slice-Mode: Tasten ausserhalb der Slices bleiben stumm und wuergen nichts ab
    int sliceIdx = -1;
    if (sliceOn.load() && note >= 0)
    {
        sliceIdx = note - keyRange.note();
        if (sliceIdx < 0 || sliceIdx >= sliceNum.load())
            return;
    }

    const float chokeStep = 1.0f / (float) juce::jmax (1.0, currentSampleRate * chokeFadeMs / 1000.0);

    // Mono: jeder Hit wuergt die vorherigen ab. Poly: nur dieselbe Note (und Vorhoeren) wird abgewuergt.
    const bool poly = param (pPoly) > 0.5f && note >= 0;
    Voice* target = nullptr;
    for (auto& v : voices)
    {
        if (v.active)
        {
            if (! poly || v.note == note || v.note < 0)
                v.fadeStep = juce::jmax (v.fadeStep, chokeStep);
        }
        else if (target == nullptr)
            target = &v;
    }

    if (target == nullptr)
    {
        target = &voices[0];
        for (auto& v : voices)
            if (v.age < target->age)
                target = &v;
    }

    const float vel = (float) midiVelocity / 127.0f;
    const float sens = param (pVelocity);

    auto& v = *target;
    v = Voice();
    v.active = true;
    v.note = note;
    v.age = ++voiceCounter;
    v.velocityGain = (1.0f - sens) + sens * vel * vel;
    if (sliceIdx < 0 && param (pChromatic) > 0.5f && note >= 0)
    {
        const float root = effectiveRoot.load();
        v.noteOffset = (float) note - (root > noPitch + 1.0f ? root : (float) rootC3);
    }
    else
        v.noteOffset = 0.0f;

    if (s != nullptr)
    {
        const int n = s->buffer.getNumSamples();
        const double start = (double) param (pStart) * n;
        const double len   = (double) param (pLength) * (n - start);
        v.sampleActive = true;
        double regionEnd = juce::jmin ((double) n - 1.0, start + len);
        double regionStart = start;
        if (sliceIdx >= 0)
        {
            regionStart = (double) juce::jlimit (0, n - 1, sliceBoundsArr[sliceIdx].load());
            regionEnd   = (double) juce::jlimit (0, n - 1, sliceBoundsArr[sliceIdx + 1].load());
            if (regionEnd <= regionStart + 1.0)
                regionEnd = juce::jmin ((double) n - 1.0, regionStart + 2.0);
            v.sliced = true;
        }
        v.reversed = param (pReverse) > 0.5f;
        v.looping  = sliceIdx < 0 && param (pLoop) > 0.5f;
        v.position     = v.reversed ? regionEnd : regionStart;
        v.position0    = v.position;
        v.endPosition  = v.reversed ? regionStart : regionEnd;
        v.baseIncrement = s->sampleRate / currentSampleRate;
    }

    if (! v.sampleActive)
        v.active = false;
}

void ScrapeProcessor::releaseVoices (int note)
{
    float rel = param (pRelease);
    if (rel >= releaseOffValue - 0.5f)
    {
        if (param (pLoop) < 0.5f)
            return; // One-Shot
        rel = 20.0f; // Loop: Note-Off muss immer enden, sonst laeuft er ewig
    }

    const float coeff = decayCoeff (rel, currentSampleRate);
    for (auto& v : voices)
        if (v.active && v.note == note && ! v.releasing)
        {
            v.releasing = true;
            v.releaseCoeff = coeff;
        }
}

void ScrapeProcessor::renderVoices (juce::AudioBuffer<float>& out, int startSample, int numSamples, const SampleData* s)
{
    const int outChannels = out.getNumChannels();
    const int srcChannels = s != nullptr ? s->buffer.getNumChannels() : 0;
    const int n = s != nullptr ? s->buffer.getNumSamples() : 0;
    const double sr = currentSampleRate;

    const double attackSamples = param (pAttack) * 0.001 * sr;
    const double holdSamples   = param (pHold)   * 0.001 * sr;
    const bool   decayOn       = param (pDecay) < decayOffValue - 0.5f;
    const float  ampCoeff      = decayOn ? decayCoeff (param (pDecay), sr) : 1.0f;
    const float  pitchCoeff    = decayCoeff (param (pPitchDecay), sr);
    const float  transpose     = param (pTranspose);
    const float  pitchAmt      = param (pPitchAmt);
    const double endFade       = sr * 0.002;

    for (int i = 0; i < numSamples; ++i)
    {
        float l = 0.0f, r = 0.0f;

        for (auto& v : voices)
        {
            if (! v.active)
                continue;

            const float pe = v.pitchEnv > envFloor ? v.pitchEnv : 0.0f;
            v.pitchEnv *= pitchCoeff;
            const float common = v.velocityGain * v.fadeGain * v.releaseGain;

            if (v.sampleActive && s == nullptr)
                v.sampleActive = false;

            if (v.sampleActive)
            {
                switch (v.envStage)
                {
                    case 0:
                        if (attackSamples < 1.0 || v.envSamples >= attackSamples)
                        { v.envStage = 1; v.envSamples = 0.0; v.envLevel = 1.0f; }
                        else
                            v.envLevel = (float) (v.envSamples / attackSamples);
                        break;
                    case 1:
                        v.envLevel = 1.0f;
                        if (decayOn && v.envSamples >= holdSamples) { v.envStage = 2; v.envSamples = 0.0; }
                        break;
                    default:
                        v.envLevel *= ampCoeff;
                        break;
                }
                v.envSamples += 1.0;

                const int   idx  = (int) v.position;
                const float frac = (float) (v.position - idx);
                auto at = [&] (int ch, int k) { return s->buffer.getSample (ch, juce::jlimit (0, n - 1, k)); };

                const double remaining = v.reversed ? v.position - v.endPosition : v.endPosition - v.position;
                const double inc = v.baseIncrement * std::exp2 ((transpose + v.noteOffset + pitchAmt * pe) / 12.0f);
                const float  endGain = v.looping ? 1.0f : (float) juce::jlimit (0.0, 1.0, (remaining / inc) / endFade);

                float intro = 1.0f;
                if (v.sliced)
                {
                    v.sinceStart += 1.0;
                    intro = (float) juce::jmin (1.0, v.sinceStart / (sr * 0.0015));
                }
                const float amp = v.envLevel * endGain * common * intro;
                const float sl = hermite (at (0, idx - 1), at (0, idx), at (0, idx + 1), at (0, idx + 2), frac);
                const float sr2 = srcChannels > 1
                    ? hermite (at (1, idx - 1), at (1, idx), at (1, idx + 1), at (1, idx + 2), frac) : sl;

                l += sl * amp;
                r += sr2 * amp;

                v.position += v.reversed ? -inc : inc;
                if (v.looping)
                {
                    const double len = std::abs (v.endPosition - v.position0);
                    if (len > 2.0)
                    {
                        if (v.reversed && v.position <= v.endPosition)       v.position += len;
                        else if (! v.reversed && v.position >= v.endPosition) v.position -= len;
                    }
                }
                if ((v.reversed ? v.position <= v.endPosition : v.position >= v.endPosition) || (v.envStage == 2 && v.envLevel <= envFloor))
                    v.sampleActive = false;
            }

            if (v.releasing)
                v.releaseGain *= v.releaseCoeff;
            if (v.fadeStep > 0.0f)
                v.fadeGain -= v.fadeStep;

            if (! v.sampleActive || v.fadeGain <= 0.0f || v.releaseGain <= envFloor)
                v.active = false;
        }

        if (outChannels == 1)
            out.addSample (0, startSample + i, 0.5f * (l + r));
        else
        {
            out.addSample (0, startSample + i, l);
            out.addSample (1, startSample + i, r);
        }
    }
}

void ScrapeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int numSamples = buffer.getNumSamples();
    keyRange.process (midi);   // Learn

    {
        const juce::SpinLock::ScopedTryLockType tl (sampleLock);
        const SampleData* s = tl.isLocked() ? currentSample.get() : nullptr;

        if (stopRequested.exchange (false))
            for (auto& v : voices)
                if (v.active)
                    v.fadeStep = 1.0f / (float) (currentSampleRate * chokeFadeMs / 1000.0);

        if (previewRequested.exchange (false) && s != nullptr)
            startVoice (-1, 100, s);
        if (const int ps = previewSliceReq.exchange (-1); ps >= 0 && s != nullptr)
            startVoice (keyRange.note() + ps, 100, s);

        int pos = 0;
        for (const auto meta : midi)
        {
            const auto msg = meta.getMessage();
            const int when = juce::jlimit (0, numSamples, meta.samplePosition);

            if (when > pos)
            {
                renderVoices (buffer, pos, when - pos, s);
                pos = when;
            }

            if (msg.isNoteOn())
                startVoice (msg.getNoteNumber(), msg.getVelocity(), s);
            else if (msg.isNoteOff())
                releaseVoices (msg.getNoteNumber());
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
                for (auto& v : voices)
                    if (v.active)
                        v.fadeStep = 1.0f / (float) (currentSampleRate * chokeFadeMs / 1000.0);
        }

        if (pos < numSamples)
            renderVoices (buffer, pos, numSamples - pos, s);

        // Playhead der juengsten Stimme
        float newest = -1.0f;
        juce::uint32 newestAge = 0;
        if (s != nullptr)
            for (auto& v : voices)
                if (v.active && v.sampleActive && v.fadeStep == 0.0f && v.age > newestAge)
                {
                    newestAge = v.age;
                    newest = (float) (v.position / s->buffer.getNumSamples());
                }
        playPosition = newest;
    }

    processToneCut (buffer);

    // Output-Gain
    gainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (param (pGain)));
    if (gainSmoothed.isSmoothing())
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = gainSmoothed.getNextValue();
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.setSample (ch, i, buffer.getSample (ch, i) * g);
        }
    }
    else
        buffer.applyGain (gainSmoothed.getTargetValue());

    const float peak = buffer.getMagnitude (0, numSamples);
    const float prevPeak = outputPeak.load();
    outputPeak = peak > prevPeak ? peak : prevPeak * 0.9f;
}

//==============================================================================
void ScrapeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    state.setProperty ("samplePath", getLoadedFile().getFullPathName(), nullptr);
    state.setProperty ("rootOverride", rootOverride.load(), nullptr);
    state.setProperty ("lastUrl", lastUrl, nullptr);
    state.setProperty ("captureSource", captureSource.load(), nullptr);
    state.setProperty ("inputDevice", inputDevice, nullptr);
    state.setProperty ("inputChannel", inputChannel, nullptr);
    state.setProperty ("inputCount", inputCount, nullptr);
    state.setProperty ("exportNormalize", exportNormalize, nullptr);
    state.setProperty ("sliceOn", sliceOn.load(), nullptr);
    state.setProperty ("sliceType", sliceType.load(), nullptr);
    state.setProperty ("sliceSens", sliceSens.load(), nullptr);
    state.setProperty ("sliceCount", sliceCount.load(), nullptr);
    state.setProperty ("sliceFirstKey", keyRange.note(), nullptr);
    state.setProperty ("theme", theme, nullptr);
    state.setProperty ("editorWidth", editorWidth, nullptr);
    state.setProperty ("editorHeight", editorHeight, nullptr);
    state.setProperty ("browserCollapsed", browserCollapsed, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ScrapeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (! state.isValid())
            return;

        const juce::String path = state.getProperty ("samplePath").toString();
        const int savedRoot = (int) state.getProperty ("rootOverride", rootNone);
        lastUrl = state.getProperty ("lastUrl").toString();
        captureSource = (int) state.getProperty ("captureSource", (int) CaptureSource::tap);
        if (captureSource.load() == (int) CaptureSource::page && ProcessTap::isSupported())
            captureSource = (int) CaptureSource::tap;
        inputDevice = state.getProperty ("inputDevice").toString();
        inputChannel = (int) state.getProperty ("inputChannel", 0);
        inputCount = (int) state.getProperty ("inputCount", 2);
        if (captureSource.load() == (int) CaptureSource::input && inputDevice.isEmpty())
            captureSource = (int) CaptureSource::tap;
        exportNormalize = (bool) state.getProperty ("exportNormalize", true);
        sliceType = (int) state.getProperty ("sliceType", 0);
        sliceSens = (float) (double) state.getProperty ("sliceSens", 0.5);
        sliceCount = (int) state.getProperty ("sliceCount", 8);
        keyRange.set ((int) state.getProperty ("sliceFirstKey", KeyRange::standard));
        theme = juce::jlimit (0, 3, (int) state.getProperty ("theme", 0));
        editorWidth = juce::jlimit (1280, 2600, (int) state.getProperty ("editorWidth", 1280));
        editorHeight = juce::jlimit (780, 1500, (int) state.getProperty ("editorHeight", 780));
        browserCollapsed = (bool) state.getProperty ("browserCollapsed", false);
        apvts.replaceState (state);
        sliceOn = (bool) state.getProperty ("sliceOn", false);

        if (path.isNotEmpty())
        {
            juce::File f (path);
            if (f.existsAsFile())
                loadSample (f, false);   // setzt den Root auf Auto zurueck ...
        }
        setRootOverride (savedRoot);     // ... darum danach wiederherstellen
        updateSlices (true);
    }
}

juce::AudioProcessorEditor* ScrapeProcessor::createEditor()
{
    return new ScrapeEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ScrapeProcessor();
}
