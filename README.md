# Scrape

A sampler with a browser inside. Browse any website, press REC, trim the take, play it from your keyboard (chromatic, as a loop or in slices), or drag it out as a WAV into your DAW or Finder.

by Dani Koenig. Formats: VST3, AU, CLAP. macOS, Apple Silicon. Manuals: `docs/Scrape-Manual-EN.pdf`, `docs/Scrape-Manual-DE.pdf`.

## How it works

1. Open a page in the built-in browser and start the sound you want.
2. Press REC. Press again to stop: the take appears in the editor and the page is paused.
3. Drag the S and E markers to trim (Command + wheel zooms, markers snap to zero crossings). TRIM cuts for good.
4. Play the sample with MIDI: chromatic (root note C3 by default, detectable), as a loop, reversed, or in slice mode (one slice per key, from C1, transient sensitivity like ReCycle).
5. Drag the DRAG SAMPLE pill (or a slice, or all slices) into a DAW track or Finder to get 24-bit WAV files.

Recordings are stored in `~/Music/Scrape`, exports in `~/Music/Scrape/Export`.

## Recording sources

- Browser sound (direct): records the sound of the built-in browser (Core Audio process tap, macOS 14.2 or newer). macOS only allows this if your DAW has the permission, and it usually does not ask: see below.
- Audio input: any input channel pair, for example a loopback. Use it to sample other apps (Spotify, Safari ...): route the app to the input, hide the browser with the BROWSER button, pick the input in the source menu.

## Silent recording? Allow your DAW (once)

1. Open System Settings > Privacy & Security > Screen & System Audio Recording.
2. Under "System Audio Recording Only", click + and add your DAW (Ableton Live, Bitwig Studio ...). Switch it on.
3. Quit the DAW completely and start it again.

Every DAW needs its own permission. If a recording stays silent, Scrape shows these steps and a button that opens the settings.

## Sampler

Chromatic or fixed pitch, mono/poly, transpose, velocity, gain, start/length, attack, hold, decay, release (Off = one-shot), pitch envelope, tone, low cut, high cut, loop, reverse.

## Manual PDFs

    python3 tools/manual/make_manual.py <version> docs/screenshot.png docs

## Build

    cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
    cmake --build build --target Scrape_VST3 Scrape_AU Scrape_CLAP
