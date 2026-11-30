#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>
#include <vector>

// Slice-Erkennung: Transienten (Onset-Verhaeltnis pro Frame) oder gleich lange Teile.
namespace Slicer
{
    constexpr int maxSlices = 64;
    constexpr int hop = 128;
    constexpr int frameLen = 256;

    // Verhaeltnis Energie / Mittel der letzten Frames, pro Frame (Hop 128). Einmal pro Sample berechnen.
    inline std::vector<float> analyse (const juce::AudioBuffer<float>& buf)
    {
        const int n = buf.getNumSamples();
        const int numCh = buf.getNumChannels();
        std::vector<float> mono ((size_t) n, 0.0f);
        for (int ch = 0; ch < numCh; ++ch)
        {
            const float* d = buf.getReadPointer (ch);
            for (int i = 0; i < n; ++i)
                mono[(size_t) i] += d[i] / (float) juce::jmax (1, numCh);
        }
        // Vorbetonung: Hoehen zaehlen mehr, Bass-Grundton loest keine falschen Onsets aus
        for (int i = n - 1; i > 0; --i)
            mono[(size_t) i] -= 0.97f * mono[(size_t) i - 1];

        const int frames = juce::jmax (0, (n - frameLen) / hop + 1);
        std::vector<float> energy ((size_t) frames, 0.0f);
        float maxE = 0.0f;
        for (int k = 0; k < frames; ++k)
        {
            double e = 0.0;
            const float* p = mono.data() + (size_t) k * hop;
            for (int i = 0; i < frameLen; ++i)
                e += (double) p[i] * p[i];
            energy[(size_t) k] = (float) (e / frameLen);
            maxE = juce::jmax (maxE, energy[(size_t) k]);
        }

        const float floorE = juce::jmax (1.0e-10f, maxE * 1.0e-4f);
        std::vector<float> ratio ((size_t) frames, 0.0f);
        constexpr int back = 16;
        for (int k = 0; k < frames; ++k)
        {
            double sum = 0.0;
            int cnt = 0;
            for (int j = juce::jmax (0, k - back); j < k; ++j) { sum += energy[(size_t) j]; ++cnt; }
            const float mean = cnt > 0 ? (float) (sum / cnt) : energy[(size_t) k];
            ratio[(size_t) k] = (energy[(size_t) k] + floorE) / (mean + floorE);
        }
        return ratio;
    }

    // Slice-Starts (absolute Sampleposition) im Ausschnitt [i0, i1). Der erste Slice beginnt immer bei i0.
    // sens 0..1: je hoeher, desto mehr Slices.
    inline std::vector<int> pickTransients (const std::vector<float>& ratio, int i0, int i1, double sr, float sens)
    {
        std::vector<int> out { i0 };
        // Schwelle in dB ueber dem lokalen Mittel: bei hoher Empfindlichkeit schon kleine Anstiege (weiche Klaenge)
        const float inv = 1.0f - juce::jlimit (0.0f, 1.0f, sens);
        const float thr = std::pow (10.0f, (14.0f * std::pow (inv, 1.6f) + 0.25f) / 10.0f);
        const int minGap = juce::jmax (hop, (int) (sr * 0.04));
        const int frames = (int) ratio.size();

        struct Cand { int pos; float strength; };
        std::vector<Cand> cands;
        constexpr int w = 4;
        for (int k = 1; k < frames; ++k)
        {
            const float r = ratio[(size_t) k];
            if (r < thr)
                continue;
            bool isMax = true;
            for (int j = juce::jmax (0, k - w); j <= juce::jmin (frames - 1, k + w); ++j)
                if (ratio[(size_t) j] > r || (ratio[(size_t) j] == r && j < k)) { isMax = false; break; }
            if (! isMax)
                continue;
            const int pos = juce::jmax (0, k * hop - hop);
            if (pos > i0 + minGap && pos < i1 - minGap)
                cands.push_back ({ pos, r });
        }

        // Zu dicht beieinander: der staerkere gewinnt
        std::sort (cands.begin(), cands.end(), [] (const Cand& a, const Cand& b) { return a.strength > b.strength; });
        std::vector<Cand> kept;
        for (auto& c : cands)
        {
            bool ok = std::abs (c.pos - i0) > minGap;
            for (auto& k : kept)
                if (std::abs (k.pos - c.pos) < minGap) { ok = false; break; }
            if (ok && (int) kept.size() < maxSlices - 1)
                kept.push_back (c);
        }
        std::sort (kept.begin(), kept.end(), [] (const Cand& a, const Cand& b) { return a.pos < b.pos; });
        for (auto& c : kept)
            out.push_back (c.pos);
        return out;
    }

    inline std::vector<int> equalParts (int i0, int i1, int count)
    {
        count = juce::jlimit (1, maxSlices, count);
        std::vector<int> out;
        for (int i = 0; i < count; ++i)
            out.push_back (i0 + (int) ((juce::int64) (i1 - i0) * i / count));
        return out;
    }
}
