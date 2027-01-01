## Scrape 2.0.0

**Silent recordings explained and easy to fix.** macOS only records the browser sound if your DAW has the permission for system audio, and it usually does not ask for it.

- If the page plays but macOS delivers only silence, Scrape now shows a note with the three steps, the name of your DAW and a button that opens the right settings page
- A completely silent take is no longer saved, and it no longer replaces the sample you already have

**New menu (three lines, top right)**

- **Themes:** Init, Light Gray, Dark, Colorblind
- **Keyboard range:** put slice 1 on another key, for example C3 if you play a small keyboard. With Learn you just press the key. The start value for new instances is shared with Keeper, CHOP, Chopper and Repetitor
- **INIT:** sample, slices and all knobs back to start. Your recordings stay in ~/Music/Scrape

Projects made with older versions open as before. Manuals (EN and DE), install notes and README are updated.

## Scrape 1.9.4

- Manuals (EN and DE) updated: window size and start page as in 1.9.2 / 1.9.3

## Scrape 1.9.3

- The window now starts at 1280 x 780 and can only be made larger, not smaller, so the knobs stay a good size (a smaller saved size is raised to the new minimum)

## Scrape 1.9.2

- The browser now opens freesound.org by default (the last visited page is still restored)

## Scrape 1.9.1

- Manuals (English and German) added to the download and the installer package
- README and install notes updated
- Sites menu is alphabetical and has new entries: Mixcloud, NTS Radio, Radio Garden, TuneIn, BBC Sound Effects, Pixabay Sound Effects, Zapsplat, Looperman, myNoise and Xeno-canto (birds)

## Scrape 1.9.0

- New BROWSER button in the header: hides the built-in browser (the page is paused) and gives the plugin the full width, so the waveform gets much wider. Click again to bring the browser back. The state is saved with the project
- To record other apps (Spotify, Safari, Chrome ...), pick an audio input in the source menu, e.g. a loopback channel pair
- The "System audio" and "One app" entries of 1.8.0 are removed again: they did not deliver sound on all Macs, and the audio input route is more reliable

## Scrape 1.7.0

- Start and end markers snap to the next rising zero crossing while you drag them, so loops and cuts do not click (hold Shift to place them freely)
- Zoomed in far enough, the waveform shows the real sample values as a fine curve with a dot per sample
- Space bar starts and stops the preview (click into the plugin window once so it gets the keyboard focus; depends on the host)
- With LOOP on, pressing PLAY while the loop runs now stops it (before it only retriggered)

## Scrape 1.6.0

- Zoom in the waveform: Command + mouse wheel zooms at the mouse position (pinch on a trackpad works too). Down to a few milliseconds, so start / end and slice markers can be set precisely
- While zoomed: normal wheel or sideways scroll moves the view, a small overview bar at the bottom shows where you are (drag it to scroll)
- Double-click shows the whole sample again. Resetting the trim is Alt + double-click while zoomed

## Scrape 1.5.0

- New action row under the waveform: PLAY, REVERSE and LOOP as three equally sized square buttons across the full width
- New LOOP: repeats the trimmed part while the key is held (not used in slice mode; Note-Off always ends it, even with Release Off)
- Normalize export is now a small switch next to the drag button
- Clearer source menu: "From the browser" (Browser sound, direct) and "From an audio input" (loopback, line-in, interface; loopback devices first)
- If the browser sound stays silent, the status line suggests picking an audio input with a loopback
- Stopping a recording also pauses the video / audio in the browser, so you can work on the take right away (press play on the page to continue)
- The Hold knob is dimmed while Decay is Off, because Hold only works together with Decay

## Scrape 1.3.4

- The slice settings sit under the waveform now (no popup): sensitivity and the key of the first slice (< > by one key, Shift by an octave). The SLICE button in the header switches the slice mode on and off directly, moving the sensitivity switches it on as well
- Less space between SCRAPE and "by Dani Koenig", like in the other plugins
- The slice sensitivity curve is back as in 1.3.1

## Scrape 1.3.3

- Slice mode reacts better to soft sounds (piano, pads): higher sensitivity values now also find small rises in level

## Scrape 1.3.2

- Browser sound: if none of the page's WebKit processes plays sound but another WebKit process does (for example the shared GPU process), that one is tapped too
- The status line shows the level of every input stream while recording, e.g. "levels silent / -18 dB", to find out where the sound arrives

## Scrape 1.3.1

- Slice mode like ReCycle: the sensitivity runs from 0 to 99 (more slices with higher values). The equal-parts option is gone, because a browser sound is not in sync with your project
- Click a slice in the waveform to select it and play it. PLAY plays the selected slice
- Click the triangle of a marker to switch it off (the slice merges with the one before) or on again
- DRAG takes the selected slice as a WAV into your DAW or Finder, e.g. only the snare. With no slice selected it takes all slices as single files (Name_01, Name_02 ...). NORMALIZE EXPORT applies to each slice

## Scrape 1.3.0

- New SLICE mode (button in the header): cuts the trimmed part into slices, one slice per key, starting on C1 (like Ableton Simpler). Slices by transients (sensitivity) or in equal parts, every slice plays at its original pitch. The slice lines and key names show in the waveform. Off by default
- The window can be resized (drag the corner or resize it in your DAW), the size is saved with the project
- Bigger SCRAPE title
- The root note: click it and pick a note and an octave in the popup. "Detect pitch" and "Reset to C3" are in the popup too
- The player starts in MONO (new instances)
- Browser sound: the plugin no longer assumes which two channels carry the page audio. It picks the stereo pair that has signal, and the status line shows the layout and the pair it uses, e.g. "[in: 20+2 ch, using 21/22]"

## Scrape 1.2.1

- Recordings are normalised to -1 dBFS, so every take is as loud as the rest of your project (before: as quiet as the source, e.g. a loopback input)
- The pitch detection is off by default: the root note is C3. "Detect pitch" in the root menu turns it on for tonal sounds
- Simpler source menu: "Browser sound" or "Audio input"

## Scrape 1.2.0

- New source INPUT: record from any audio input, e.g. a loopback channel pair (Loopback, BlackHole, or the loopback channels of your interface). Pick it in the source menu next to REC. Loopback devices are listed first
- TAP stays the default
- Fixed: TAP recording with audio interfaces that have many inputs (garbled, ringing sample). The page audio is now taken from the right channels
- The status line shows the input layout while recording, e.g. "[in: 1 buf, 20 ch]"
- INPUT needs microphone access for your DAW (macOS asks once)


## Scrape 1.1.3

- Fixed: if one channel of a take is completely silent, the other one is copied, so recordings are no longer left-only

## Scrape 1.1.2

- Fixed: TAP recordings were left-channel only. Both channels are recorded now
- New TRIM button next to CLEAR: cuts the sample to the part between S and E for good (saves a new WAV, the original stays)

## Scrape 1.1.1

- CLAP added (Bitwig, Reaper ...), next to VST3 and AU
- CLEAR button next to REC: removes the sample so you can record again (the WAV stays in ~/Music/Scrape)
- PAGE capture: web audio now starts reliably after your first click in the page
- Plugin only, no Standalone app

Downloads: `Scrape-Installer.pkg` (VST3 + AU + CLAP), `Scrape-VST3-macOS-arm64.zip`, `Scrape-Uninstaller.pkg`.
TAP recording needs macOS 14.2 or newer and the system audio permission for your DAW. See INSTALL.txt.
Only the newest release is kept.
