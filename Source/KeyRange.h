#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>

// KEYBOARD RANGE: auf welcher Taste Pad 1 liegt. Dieselbe Datei in KEEPER, CHOP, CHOPPER, Repetitor und Scrape.
// Der Wert gehoert zum Projekt. Projekte ohne Angabe (aeltere Versionen) bleiben auf C1.
class KeyRange
{
public:
    static constexpr int standard = 36, highest = 112;   // C1 (Zaehlung wie Ableton und Bitwig)

    KeyRange() : base (readDefault()) {}

    int note() const                { return base.load(); }
    int shift() const               { return note() - standard; }   // alles andere wandert mit
    void set (int n)                { base.store (juce::jlimit (0, highest, n)); learning.store (false); }
    bool isLearning() const         { return learning.load(); }

    // Audio-Thread, vor dem Auswerten der Noten: die naechste gespielte Taste wird Pad 1
    void process (const juce::MidiBuffer& midi)
    {
        if (! learning.load()) return;
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOn()) { set (m.getNoteNumber()); return; }
        }
    }

    static juce::String name (int n) { return juce::MidiMessage::getMidiNoteName (n, true, true, 3); }

    // Gemeinsamer Startwert fuer neue Instanzen aller vier Plugins
    static juce::File defaultFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (
           #if JUCE_MAC
            "Application Support/"
           #endif
            "Dani Koenig/keyboard-range.txt");
    }
    static int readDefault()
    {
        const auto f = defaultFile();
        const auto t = f.existsAsFile() ? f.loadFileAsString().trim() : juce::String();
        return t.isNotEmpty() && t.containsOnly ("0123456789") ? juce::jlimit (0, highest, t.getIntValue()) : standard;
    }
    static bool writeDefault (int n)
    {
        const auto f = defaultFile();
        f.getParentDirectory().createDirectory();
        return f.replaceWithText (juce::String (n));
    }

    // Menue. what = "Pad 1" oder "Channel 1"
    void addTo (juce::PopupMenu& m, const juce::String& what, juce::LookAndFeel* lnf) const
    {
        juce::PopupMenu s;
        s.setLookAndFeel (lnf);
        const int n = note();
        bool listed = false;
        for (int o = 0; o < 5; ++o)
        {
            const int k = 24 + 12 * o;
            listed = listed || k == n;
            s.addItem (firstId + o, what + " on " + name (k) + (k == standard ? "  (standard)" : ""), true, k == n);
        }
        if (! listed) s.addItem (firstId + 9, what + " on " + name (n), true, true);
        s.addSeparator();
        s.addItem (firstId + 5, isLearning() ? juce::String ("Learn: waiting for a key. Click to cancel")
                                             : "Learn: press the key for " + what.toLowerCase(), true, isLearning());
        s.addSeparator();
        const bool isDef = readDefault() == n;
        s.addItem (firstId + 6, "Start new instances on " + name (n), ! isDef, isDef);
        m.addSectionHeader ("KEYBOARD RANGE");
        m.addSubMenu (what + " on " + name (n), s);
    }

    // Antwort auf das Menue: leer = gehoerte nicht hierher, sonst der Text fuer die Anzeige
    juce::String handle (int id, const juce::String& what)
    {
        if (id < firstId || id > firstId + 9) return {};
        const int i = id - firstId;
        if (i < 5) set (24 + 12 * i);
        if (i == 5)
        {
            const bool on = ! learning.load();
            learning.store (on);
            return on ? "PRESS THE KEY FOR " + what.toUpperCase() : juce::String ("LEARN CANCELLED");
        }
        if (i == 6) return writeDefault (note()) ? "NEW INSTANCES START ON " + name (note()) : juce::String ("COULD NOT SAVE");
        return what.toUpperCase() + " ON " + name (note());
    }

private:
    static constexpr int firstId = 9000;
    std::atomic<int> base;
    std::atomic<bool> learning { false };
};
