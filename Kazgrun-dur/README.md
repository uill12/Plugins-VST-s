# Kazgrun-dur

A merged-core hybrid synthesizer (VST3). Every voice runs three cores at once,
Gold (FM), Lapis (subtractive) and Carnelian (granular), and six cross-feed
edges let each core feed, modulate or ring the other two.

Engine spec: https://claude.ai/artifact/DN6ZhbrLwudSe5F2pnLZhS

## Layout

- `engine/` plain C++17 engine, no JUCE: `Params.h` (every parameter, stable IDs),
  `Cores.h`, `Wolfram.h`, `Modulation.h`, `Fx.h`, `Engine.h/.cpp`
- `tools/render.cpp` offline renderer: plays demo patches, writes WAVs, reports peak, NaN and CPU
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
