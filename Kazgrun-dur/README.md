# Kazgrun-dur

A merged-core hybrid synthesizer (VST3). Every voice runs three cores at once,
Gold (FM), Lapis (subtractive) and Carnelian (granular), and six cross-feed
edges let each core feed, modulate or ring the other two.

Engine spec: https://claude.ai/artifact/DN6ZhbrLwudSe5F2pnLZhS

## Layout

- `engine/` plain C++17 engine, no JUCE: `Params.h` (every parameter, stable IDs),
  `Cores.h`, `Body.h` (modal body resonator), `Wolfram.h`, `Modulation.h`, `Fx.h`, `Engine.h/.cpp`
- `tools/render.cpp` offline renderer: plays demo patches, writes WAVs, reports peak, NaN and CPU
- `tools/render_presets.cpp` (`kz_presets <folder> [probe]`) renders every factory preset and
  prints level, loudness and brightness figures; `probe` plays the same two notes for all
  presets so their timbres can be compared
- `plugin/` JUCE 8 wrapper (VST3 + standalone) with the v3 editor (`plugin/ui/`: Theme, Sigils, Controls, Views)
- `installer/` Inno Setup script for the Windows installer
- `.github/workflows/build.yml` Windows build on GitHub Actions

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

JUCE 8 is fetched by CMake. Set `-DKZ_BUILD_PLUGIN=OFF` to build only the engine
and renderer. On Windows, use Visual Studio 2022 and the same two commands; the
VST3 lands in `build/KazgrunDur_artefacts/Release/VST3/`.

Render the demo patches: `build/kz_render <output folder>`.

## Rules

- Never rename a parameter ID in `engine/Params.h`, and add new parameters only
  at the end, so saved projects and mod matrix routes keep working.

## Body and presets

Each voice ends in a Body stage after the voice filter: eight tuned resonators shaped as
Wood, String, Tube, Glass, Metal or Box, driven by the voice and struck by a short pick at
note start (controls in the Filter & Body pop-up). The 120 factory presets (in
`plugin/Presets.cpp`) sit in 12 families of 10 deliberately different archetypes, each with an evocative name, a plain sound
type ("Undertow · bass"), its own colour, sigil and motif in the browser. Effects are used
only where they help a sound. Preset loudness is matched by a per-preset trim (measured with
`kz_presets`, 90th percentile of 400 ms windows, target -14 dB). The master gain sits before
the effects, so a trim also changes how hard Forge and Seal are driven.

## Arp, note repeats and rule lanes

The Arp & Repeats card has two sections, each with its own pop-up. Arp is the arpeggiator.
Repeats replays each played note when the arp is off: Count hits at a Rate, each quieter by
Fade and shifted by Pitch step semitones; the played note and every hit are gated by Gate,
and the last step rings while the key is held.

Each section runs its own rule lane: an elementary cellular automaton (16 cells, wrapping)
with a chosen rule number (0-255, shown as its eight neighbourhood patterns, click one to
flip it) and seed (Centre, Random, Note, or Flow to keep evolving across notes). The lane
steps once per hit, and cells around the centre decide what each hit does:

| cell | drives |
|------|--------|
| c    | whether the hit sounds (Steps or Repeat trigger set to Rule / Rule inverse); arp Rule mode picks notes from cells c..c+3 |
| c+1  | accent (louder, or quieter when the cell is empty) |
| c-1  | pitch step (+/- semitones) |
| c+2  | long or short gate |
| c-2..c | pan position |
| c+3  | echo throw: the hit is sent to the echo (opens the echo even when it is off) |
| live cells in the row | filter cutoff (up to +/-3 octaves) |

The Drives knobs set how much of each is applied, so rule 90 (Sierpinski), 30 (chaos),
110 (universal) or 184 (traffic) each give a recognisable pattern of accents, pitches,
lengths and positions.

## Wolfram Logic: sieve and gate

The two Wolfram units (each an elementary automaton with Rule, Width, Clock, Seed, Mutate,
Tap cell and Window) can still be mod-matrix sources, and they also play the sound directly:

- **Harmonic sieve** (card: Sieve knob under unit 1). Each voice runs 16 band-passes on
  harmonics 1-16 of its note. The chosen unit's cells, read from the tap cell onward, open
  (live) or close (dead) each harmonic, so every clock step re-voices the timbre: rule 90
  thins it into Sierpinski chords, rule 30 flickers, rule 150 moves in symmetric steps.
  Focus narrows the bands (more vocal and glassy), Glide sets how fast harmonics fade in
  and out, Octave moves the series when the oscillators sit an octave down, and Keep root
  holds the fundamental open.
- **Cell gate** (card: Gate knob under unit 2). The chosen unit's tap cell chops the
  output: a live cell lets sound through, a dead cell cuts it by Depth. Softness rounds the
  edges, and Stereo reads the right channel from the next cell, so left and right chop in
  different patterns.

## Fonts

The editor embeds Cinzel, Inter and JetBrains Mono (all SIL Open Font License),
in `plugin/fonts/`.

## Checking the GUI without a DAW

`build/kz_snapshot_artefacts/Release/kz_snapshot <folder> [preset] [popups]` renders the
editor to `editor.png`. `popups` is a comma list of pop-ups to open first (gold, lapis, carn,
vf, env, lfo, wolfram, arp, fx0..fx5, matrix, presets, settings), written to
`editor-<popups>.png`. On Linux run it under `xvfb-run`.

The editor follows the v3 "visibility first" conventions: cards with a graph and 3 to 4
front knobs (40 px bodies), expand buttons that open non-modal pop-ups (88% opaque over a
blurred copy of the page, never over the XY orb), ether (#8FF0E0) only for modulation.

## Standalone app on Windows

The standalone app has an Audio & MIDI pop-up (speaker button in the header): driver type
(Windows Audio, DirectSound, ASIO), output device, sample rate, buffer size and the MIDI
controllers to listen to. At start the app switches on every MIDI input when none is on yet, and
switches on any controller plugged in later; the MIDI lamp under the output meter lights on each
incoming note. ASIO is compiled in when CMake gets `-DKZ_ASIO_SDK=<path>` pointing
at the Steinberg ASIO SDK; the Windows workflow downloads the SDK at build time. Steinberg
offers the ASIO SDK under GPLv3 or a proprietary licence: a binary built with it under GPLv3
must be distributed under GPLv3 terms. The installer adds a desktop shortcut (optional) and a
Start menu entry. `tools/make_icon.py` draws the app icon.
