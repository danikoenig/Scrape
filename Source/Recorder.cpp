#include "Recorder.h"
#include <cmath>

Recorder::Recorder()
{
    fifoL.resize ((size_t) fifoSize);
    fifoR.resize ((size_t) fifoSize);
}

Recorder::~Recorder()
{
    stopTimer();
}

void Recorder::begin()
{
    stopTimer();
    fifo.reset();
    accL.clear();
    accR.clear();
    accL.reserve ((size_t) (48000 * 30));
    accR.reserve ((size_t) (48000 * 30));
    rate = 0.0;
    seconds = 0.0;
    level = 0.0f;
    silentSeconds = 0.0;
    anyAudio = false;
    overflowed = 0;
    lastSourceRate = 0.0;
    recording = true;
    startTimer (20);
}

void Recorder::cancel()
{
    recording = false;
    stopTimer();
    accL.clear();
    accR.clear();
}

bool Recorder::end (juce::AudioBuffer<float>& out, double& sampleRate)
{
    recording = false;
    stopTimer();
    drain();

    const int n = (int) accL.size();
    sampleRate = rate.load();
    if (n < 256 || sampleRate <= 0.0)
    {
        accL.clear();
        accR.clear();
        return false;
    }

    out.setSize (2, n);
    std::copy (accL.begin(), accL.end(), out.getWritePointer (0));
    std::copy (accR.begin(), accR.end(), out.getWritePointer (1));
    accL.clear();
    accR.clear();
    accL.shrink_to_fit();
    accR.shrink_to_fit();
    return true;
}

void Recorder::push (const float* left, const float* right, int numFrames, double sourceRate)
{
    if (! recording.load() || numFrames <= 0 || left == nullptr || sourceRate < 8000.0 || sourceRate > 384000.0)
        return;
    if (right == nullptr)
        right = left;

    // Pegel und Stille-Erkennung (laeuft auch auf dem Audio-Thread des Systems)
    float peak = 0.0f;
    for (int i = 0; i < numFrames; ++i)
        peak = juce::jmax (peak, std::abs (left[i]), std::abs (right[i]));
    const float prev = level.load();
    level = peak > prev ? peak : prev * 0.92f;
    if (peak > 0.0005f)
    {
        anyAudio = true;
        silentSeconds = 0.0;
    }
    else
        silentSeconds = silentSeconds.load() + (double) numFrames / sourceRate;

    double r = rate.load();
    if (r <= 0.0)
    {
        rate = sourceRate;
        r = sourceRate;
    }

    const float* l = left;
    const float* rr = right;

    if (std::abs (sourceRate - r) > 0.5)
    {
        // Quelle hat eine andere Rate als die Aufnahme: umrechnen
        if (lastSourceRate != sourceRate)
        {
            resL.reset();
            resR.reset();
            lastSourceRate = sourceRate;
        }
        const double ratio = sourceRate / r;
        const int outN = (int) std::ceil ((double) numFrames / ratio) + 4;
        tmpL.assign ((size_t) outN, 0.0f);
        tmpR.assign ((size_t) outN, 0.0f);
        const int gotL = resL.process (ratio, left, tmpL.data(), outN, numFrames, 0);
        resR.process (ratio, right, tmpR.data(), outN, numFrames, 0);
        l = tmpL.data();
        rr = tmpR.data();
        numFrames = gotL;
    }

    const int free = fifo.getFreeSpace();
    const int n = juce::jmin (numFrames, free);
    if (n < numFrames)
        overflowed += 1;
    if (n <= 0)
        return;

    int start1, size1, start2, size2;
    fifo.prepareToWrite (n, start1, size1, start2, size2);
    if (size1 > 0)
    {
        std::copy (l, l + size1, fifoL.begin() + start1);
        std::copy (rr, rr + size1, fifoR.begin() + start1);
    }
    if (size2 > 0)
    {
        std::copy (l + size1, l + size1 + size2, fifoL.begin() + start2);
        std::copy (rr + size1, rr + size1 + size2, fifoR.begin() + start2);
    }
    fifo.finishedWrite (size1 + size2);
}

void Recorder::drain()
{
    const int ready = fifo.getNumReady();
    if (ready <= 0)
        return;

    int start1, size1, start2, size2;
    fifo.prepareToRead (ready, start1, size1, start2, size2);
    accL.insert (accL.end(), fifoL.begin() + start1, fifoL.begin() + start1 + size1);
    accR.insert (accR.end(), fifoR.begin() + start1, fifoR.begin() + start1 + size1);
    if (size2 > 0)
    {
        accL.insert (accL.end(), fifoL.begin() + start2, fifoL.begin() + start2 + size2);
        accR.insert (accR.end(), fifoR.begin() + start2, fifoR.begin() + start2 + size2);
    }
    fifo.finishedRead (size1 + size2);

    const double r = rate.load();
    if (r > 0.0)
        seconds = (double) accL.size() / r;
}

void Recorder::timerCallback()
{
    drain();
    if (recording.load() && seconds.load() >= maxSeconds)
    {
        recording = false;
        stopTimer();
        if (onLimitReached)
            onLimitReached();
    }
}

WaveformPeaks Recorder::getLivePeaks (int numBins) const
{
    WaveformPeaks p;
    const int n = (int) accL.size();
    if (n < 2 || numBins < 2)
        return p;

    p.mins.resize ((size_t) numBins);
    p.maxs.resize ((size_t) numBins);
    p.numSourceSamples = n;
    p.sampleRate = rate.load();
    for (int b = 0; b < numBins; ++b)
    {
        const int s0 = (int) ((juce::int64) b * n / numBins);
        const int s1 = juce::jmin (n, juce::jmax (s0 + 1, (int) ((juce::int64) (b + 1) * n / numBins)));
        float mn = 0.0f, mx = 0.0f;
        for (int i = s0; i < s1; ++i)
        {
            const float v = 0.5f * (accL[(size_t) i] + accR[(size_t) i]);
            mn = juce::jmin (mn, v);
            mx = juce::jmax (mx, v);
        }
        p.mins[(size_t) b] = mn;
        p.maxs[(size_t) b] = mx;
    }
    return p;
}
