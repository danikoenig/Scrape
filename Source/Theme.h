#pragma once
#include "Colours.h"
#include <array>

// Themes wie bei Gain, Keeper und CHOP: Init, Light Gray, Dark, Colorblind.
// Die Farben in Colours.h (ShooterColours) sind das Init-Theme und dienen zugleich als Rollen:
// Bedienelemente merken sich z.B. ShooterColours::accent, gezeichnet wird mit ScrapeTheme::role().
struct ScrapeTheme
{
    const char* name = "Init";
    const char* fontName = "";   // leer = JUCE-Standardschrift
    juce::Colour bgTop, bgBottom, card, cardBorder, inset, text, textDim, knobTrack, knobBody;
    juce::Colour accent, accent2, env, delayCol, recRed;
    juce::Colour onAccent;       // Schrift auf gefuellten Knoepfen
    juce::Colour frame;          // Rahmen ums Fenster

    juce::Colour role (juce::Colour c) const
    {
        if (c == ShooterColours::accent)   return accent;
        if (c == ShooterColours::accent2)  return accent2;
        if (c == ShooterColours::env)      return env;
        if (c == ShooterColours::delayCol) return delayCol;
        if (c == ShooterColours::clip)     return recRed;
        return c;
    }
    juce::Colour role (const juce::String& s) const { return role (juce::Colour::fromString (s)); }

    juce::Font font (float size, int style = juce::Font::plain) const
    {
        juce::FontOptions f (size, style);
       #if JUCE_MAC
        if (fontName[0] != 0) f = f.withName (fontName);
       #endif
        return juce::Font (f);
    }

    static constexpr int count = 4;
    static const ScrapeTheme& get (int index)
    {
        static const std::array<ScrapeTheme, (size_t) count> all = []
        {
            using C = juce::Colour;
            namespace S = ShooterColours;
            std::array<ScrapeTheme, (size_t) count> a;
            a[0] = { "Init", "", S::bgTop, S::bgBottom, S::card, S::cardBorder, S::inset, S::text, S::textDim, S::knobTrack, S::knobBody,
                     S::accent, S::accent2, S::env, S::delayCol, S::clip, S::bgBottom, S::accent };
            a[1] = { "Light Gray", "Avenir Next", C (0xff535353), C (0xff494949), C (0xff5c5c5c), C (0xff2a2a2a), C (0xff1f1f1f), C (0xffeeeeee),
                     C (0xffb4b4b4), C (0xff3b3b3b), C (0xff676767),
                     C (0xffff9a4d), C (0xffffc266), C (0xffffe07a), C (0xff7fd3e6), C (0xffff5c5c), C (0xff101010), C (0xff151515) };
            a[2] = { "Dark", "Helvetica Neue", C (0xff0a0a0b), C (0xff030304), C (0xff111214), C (0xff373b40), C (0xff050506), C (0xffeef1f4),
                     C (0xff868d95), C (0xff24272b), C (0xff141518),
                     C (0xffcf7a1a), C (0xffb9a27c), C (0xffaeb4bb), C (0xff4f86cf), C (0xffb3202c), C (0xff050506), C (0xff6d747c) };
            // Farben nach Okabe-Ito: auch bei Rot-Gruen-Schwaeche unterscheidbar
            a[3] = { "Colorblind", "", S::bgTop, S::bgBottom, S::card, C (0xff3a3e46), S::inset, C (0xfff4f4f4), C (0xff8d929c), S::knobTrack, S::knobBody,
                     C (0xffe69f00), C (0xfff3cf7a), C (0xfff0e442), C (0xff56b4e9), C (0xffd55e00), S::bgBottom, C (0xffe69f00) };
            return a;
        }();
        return all[(size_t) juce::jlimit (0, count - 1, index)];
    }
};

// Legt die Farben des Themes als lokale Namen an (text, accent, card ...) und F (Groesse, Stil) fuer die Schrift
#define SCRAPE_THEME(themeRef) \
    const ScrapeTheme& TH = themeRef; \
    [[maybe_unused]] const auto &bgTop = TH.bgTop, &bgBottom = TH.bgBottom, &card = TH.card, &cardBorder = TH.cardBorder, &inset = TH.inset, \
        &text = TH.text, &textDim = TH.textDim, &knobTrack = TH.knobTrack, &knobBody = TH.knobBody, &accent = TH.accent, &accent2 = TH.accent2, \
        &env = TH.env, &delayCol = TH.delayCol, &recRed = TH.recRed, &onAccent = TH.onAccent; \
    [[maybe_unused]] const auto F = [&TH] (float size, int style = juce::Font::plain) { return TH.font (size, style); };
