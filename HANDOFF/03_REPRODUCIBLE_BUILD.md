# 03 — REPRODUCIBLE WINDOWS BUILD AND DEPENDENCIES

**Exact successfully compiled source:** `ec9141397bb64282e65fee1cb575cbfd10e38f38`.  
**Build:** Albedo CP66 Experimental 1.0.66, Windows x64 CLAP + VST3.  
**Successful workflow:** https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507 (all 75 steps successful).  
**Compiled ZIP:** https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15268207587

## Required development environment

- Windows x64, Visual Studio 2022 C++ desktop/MSVC and Windows SDK; **not MinGW**.
- CMake 3.24+, C++20, Python 3.12, Git for Windows, Node.js. Playwright+Edge for GUI viewport tests, Python pefile for Windows resources, PyInstaller for target matcher bundle.
- JUCE 8 `8.0.17-security` (workflow clones from `juce-framework/JUCE`).
- `free-audio/clap-juce-extensions` with recursive `clap-libs/clap` submodule. Current workflow clones the extension tip; pin its actual SHA for future strictly identical builds.
- Microsoft WebView2 NuGet SDK `1.0.4258.31` (include and x64 WebView2LoaderStatic.lib); WebView2 Runtime installed on target Windows.
- Original PCM24 sample bank rebuilt from the verified base archive; original CC0 WaveEdit source revision `1a8d80f7a062f36eca212f92f24f2ca6329b88ff`, 24 tracked SHA-256 selections.
- CP51 selected 192-program source artifact from GitHub Actions run `44835756139`, name `Albedo_CP51_MorphTree_192_Generation_QA`.
- No separate Steinberg VST3 SDK is needed for this JUCE 8 build. Previous native-only/VST3 SDK work is **not** the current compiler path.
- RGNES Full DAW Engineer plugin/method standard is a workflow/GUI engineering dependency, **not** a compile-time library. Its private source code is not in this handoff; repository `standards/` documents its integration requirements.

## Critical distinction: repository code vs reconstructed build tree

This is a **source-reconstruction repository**, not a completely flattened C++ tree. The exact CI workflow unpacks:

- `build-sources/Albedo_CP13_CI_Source_NoBank.zip` — original native source without sample bank;
- prior authenticated patch chunks and apply scripts under `patches/` — from CP14 onward and CP50/53/58/59/60/61/62/64;
- `Albedo-JUCE-Native/` — native host processor/editor/CLAP/VST3 wrapper;
- `ui/Albedo_CP30_CP22_Landscape_3x2.html` — canonical HTML;
- CP51 original selected bank from GitHub Actions artifact;
- WaveEdit pinned CC0 material, regenerated 32 PCM24 + 24 WaveEdit source table resources;
- CP65 retimbre + CP66 root/terminal/quality generator output;
- final native preset headers and updated HTML/browser before the **second CMake configure**.

**Do not compile only the base archive and call it CP66.** The ordered reconstruction is fully described and executable in:
`.github/workflows/albedo-cp51-morph-tree-windows.yml`.

## Proven Windows recipe

1. Checkout repository at the exact source commit from the successful run:
   ```powershell
   git clone https://github.com/uill12/Plugins-VST-s.git
   cd Plugins-VST-s
   git checkout ec9141397bb64282e65fee1cb575cbfd10e38f38
   ```
2. Follow the job `windows-binaries` from `.github/workflows/albedo-cp51-morph-tree-windows.yml` **in sequence**. It authenticates the original zipped source and patch stages with preimage SHA, reconstructs the DSP, prepares JUCE/WebView2/CLAP dependencies and downloads the original CP51 selected bank.
3. Generate final presets:
   ```text
   CP51 selected input -> refine_registers -> CP59 augment_presets -> CP60 rebalance_fx
   -> CP65 retimbre_bioluminal
   -> CP66 root_materials -> wolfram_generate -> balance_generators
   -> terminal_concept_tree -> quality_candidates -> timbre_identity
   -> sync_ui_schema -> normalize_registered_ranges -> audit_integrity
   -> native program header emission + one-bank HTML catalog
   ```
   **DO NOT run the CP66 generators twice** on already-generated output and assume idempotence.
4. Configure JUCE **after the DSP resources exist**, reconfigure again **after final preset/header/HTML generation**, then build in Release:
   ```powershell
   $dspRoot = ("$PWD/Albedo-Quintessential-Synth").Replace([char]92,[char]47)
   cmake -S Albedo-JUCE-Native -B build-cp38-juce -G "Visual Studio 17 2022" -A x64 -DALBEDO_BUILD_CLAP=ON -DBUILD_TESTING=ON -DALBEDO_DSP_ROOT="$dspRoot" -DJUCE_WEBVIEW2_PACKAGE_LOCATION="$PWD/cp33-webview2-sdk"
   cmake -S Albedo-JUCE-Native -B build-cp38-juce
   cmake --build build-cp38-juce --config Release --target AlbedoNative_VST3 AlbedoNative_CLAP
   ctest --test-dir build-cp38-juce -C Release --output-on-failure
   ```
   The CI includes numerous **additional test targets**; use the complete workflow's build command rather than this abbreviated two-target example for release QA.
5. Check mandatory native symbols `clap_entry` (CLAP) and `GetPluginFactory` (VST3), and verify the resource bank bytes and `moduleinfo.json`. The successful workflow packages `dist-cp38/` after passing those tests and writes `SHA256SUMS.txt` and `CP66_EXPERIMENTAL_PACKAGE_QA.json`.
6. Test in Bitwig with ASIO4ALL, at 44.1/48/88.2/96 kHz, 64–1024 buffer sizes, idle MIDI resume, long chords, note lifecycle and GUI. CI pass is not a substitute.

## Identity/compatibility

| Field | Value |
|---|---|
| Product | Albedo Quintessential Synth JUCE |
| CMake version | 1.0.66 |
| Manufacturer code | `Albd` |
| Plugin code | `AQ32` |
| VST3 bundle | `org.vitriol.albedo.juce32` |
| CLAP ID | `org.vitriol.opussonorum.juce32` |
| Renderer | JUCE 8 WebView2 HTML + native fallback |
| Factory | 192 indexed programs, unified visible bank |
| Baseline to preserve | CP64R1 |
| CP66 status | Built, Windows CI passed, **experimental pending host approval** |

The earlier file `Albedo-JUCE-Native/Metadata/PLUGIN_IDENTITY.json` is a **historical CP34 record**; source/version metadata in the CP66 compiled artifact and CMake is authoritative. Do not change plugin IDs to mark a new version.

## Build problems and corrections already made

- RGNES CP13 corrected CTest PowerShell option from `--config` to `-C`.
- CP66 historic test version guards were updated to allow 1.0.66 (CP41, CP50, CP57, CP58, CP59, CP60, CP61).
- 181 parameter values across 169 presets needed native range normalization; now emitted before strict audit and native header generation.
- Silent engines must have actual power flag OFF, not just level 0.
- HTML material selectors have range 0–55 to match CP59 DSP; a schema synchronizer enforces this.
- CMake must reconfigure after final CP66 resources/HTML, not just at the start of the CI job.
- Previous CP66 failed runs were real failures, and were corrected rather than being ignored. The final run `46156443507` finished successfully.

## Build artifact and source addresses

- Compiled Windows ZIP: https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15268207587
- Final CP66 preset banks and reports: https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15267089666
- Reconstructed DSP artifact: https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15267039880
- CP66 generation-only QA: https://github.com/uill12/Plugins-VST-s/actions/runs/46156106142
- CP64R1 rollback source: https://github.com/uill12/Plugins-VST-s/tree/b614eea22173e0db984e0a37e030240b487daed3

GitHub Actions artifacts expire. Preserve the handoff bundle and internal ZIP hashes locally or in a verified Drive checkpoint. Do not claim external backup or synchronization without proof of the file and checksum.

