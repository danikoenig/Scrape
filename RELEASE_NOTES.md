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
