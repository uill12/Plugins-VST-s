# Kazgrun-dur

A merged-core hybrid synthesizer (VST3) built on the ideas of Stephen Wolfram's
*A New Kind of Science*: simple rules (elementary cellular automata) make the
sound, shape the patterns and draw the interface. Every voice runs three cores
at once, Gold (FM), Lapis (subtractive) and Carnelian (granular), six cross-feed
edges let each core feed, modulate or ring the other two, and each voice runs
its own automaton, the rule tone, that the cores play.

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

## Rule tone

Each voice runs an elementary automaton (8 to 32 cells, wrapping, rule 0-255, seeded from the
centre, at random or from the note). Every row becomes one cycle of sound, band-limited to the
note: in **Wave** mode the row is the waveform (live cell high, dead cell low); in **Spectrum**
mode cell k switches harmonic k+1 on or off. A new generation comes every **Step** note cycles,
so evolution is locked to pitch, and **Morph** crossfades into it. The Cores row sets how much
each core plays it: Gold's operators take the rule wave in place of the sine (modulators fully),
Lapis blends it into oscillator 1, Carnelian places its grains on the row's live cells. Rules
behave as Wolfram's four classes: class 1 settles into a fixed tone, class 2 cycles, class 3
(rule 30) churns, class 4 (rule 110) keeps building structures.

Every rule control has a step arrow on each side of its value. With **16 musical rules** on,
the knob, the arrows and the wheel move only through 4, 18, 22, 30, 45, 50, 54, 57, 60, 73, 90,
105, 106, 110, 150 and 184.

## Body and presets

Each voice ends in a Body stage after the voice filter: eight tuned resonators shaped as
Wood, String, Tube, Glass, Metal or Box, driven by the voice and struck by a short pick at
note start (controls in the Filter & Body pop-up).

The 120 factory presets (in `plugin/Presets.cpp`) are sorted two ways: by instrument
category (Bass, Lead, Pluck, Keys, Acoustic, Bell, Pad, Atmosphere, Texture, Sequence),
each drawn in the browser with its own colour and rule, and by Wolfram's behaviour class
(uniform, periodic, chaotic, complex), worked out from what moves the sound: the rule tone,
sieve, gate or lane rule's class, else LFO motion or none. Names are simple and descriptive
("Walking Bass", "Glass Vibes"). 36 presets are built on the rule tone. Loudness is matched by
a per-preset trim (measured with `kz_presets`, 90th percentile of 400 ms windows, target
-14 dB). The master gain sits before the effects, so a trim also changes how hard Forge and
Seal are driven.

User presets: the browser's Save box writes the same sound state a project stores (every
parameter, nothing else) to `Documents/Kazgrun-dur/Presets/<name>.kzpreset`. Saving a name
again replaces it, a sound identical to another saved preset is refused, and factory names are
reserved. Right-click a user tile to delete it (the file goes to the bin).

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

**Cell** picks which cell of the 16 is "c" (default 8, the centre, where a Centre seed starts),
so a lane can be tuned to the column of the pattern that suits the phrase. The Drives knobs set how much of each is applied, so rule 90 (Sierpinski), 30 (chaos),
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
  edges, Filter also closes a low-pass on dead cells, and stereo is automatic: the right side
  leans halfway toward the next cell, so the chop moves across the field when neighbours differ.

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
