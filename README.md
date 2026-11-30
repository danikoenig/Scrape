# Scrape

A browser inside a plugin, built for fast sampling. Browse any website, press REC, trim the take, play it chromatically, or drag it out as a WAV into your DAW or Finder.

by Dani Koenig. Formats: VST3, AU, Standalone. macOS, Apple Silicon.

## How it works

1. Open a page in the built-in browser (YouTube, Freesound, Bandcamp ... or any URL).
2. Press REC while the sound you want plays. Press again to stop.
3. The take appears in the editor. Drag the S and E markers to trim.
4. The trimmed part is the sample: play it with MIDI, chromatically. The root note is detected automatically if the sound is tonal (click the ROOT field to change it, default C3).
5. Drag the DRAG SAMPLE pill into a DAW track or Finder to get the trimmed part as a 24-bit WAV.

Recordings are stored in `~/Music/Scrape`, exports in `~/Music/Scrape/Export`.

## Capture modes

- TAP: records the page's sound from the system (Core Audio process tap, macOS 14.2 or newer). macOS asks once for permission to record system audio. In some DAWs the prompt is attributed to the DAW.
- PAGE: records inside the web page. No permission needed, but sites that serve media from another origin may stay silent. Use TAP then.

## Sampler

Chromatic or fixed pitch, mono/poly, transpose, velocity, gain, attack, hold, decay, release (Off = one-shot), pitch envelope, tone, low cut, high cut. Same engine as One Shooter.

## Build

    cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
    cmake --build build --target Scrape_VST3 Scrape_AU Scrape_Standalone

JUCE 8.0.4 is fetched automatically (or pass `-DJUCE_PATH=...`). GitHub Actions builds the installers on every push.
