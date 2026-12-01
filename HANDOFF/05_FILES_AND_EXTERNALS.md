# 05 — HANDOFF CONTENT INVENTORY, EXTERNAL APPS AND SOURCE LICENSES

## Physical handoff bundle intended layout

```text
Albedo_CP66_Complete_Handoff/
  START_HERE.md
  HANDOFF/
    00_START_HERE.md
    01_REQUIREMENTS_AND_METHODS.md
    02_ARCHITECTURE_PARAMETERS_GUI.md
    03_REPRODUCIBLE_BUILD.md
    04_QA_RELEASE_ROLLBACK.md
    05_FILES_AND_EXTERNALS.md
    CONTINUE_IN_NEW_CHAT.md
    SOURCE_LOCK.json
    tools/build_parameter_reference.py
  SOURCE/
    REPOSITORY_AT_COMPILED_SHA/
      .github/workflows/
      Albedo-JUCE-Native/        # JUCE processor/editor, tests, presets, tools, assets
      build-sources/              # original native CP13 source archive
      patches/                    # CP14..66 source reconstruction and preset generators
      CHECKPOINTS/                # historical engineering and QA documentation
      ui/                         # canonical 3:2 HTML
      standards/                  # RGNES GUI/DSP/release standards
      README.md
  EXTERNAL/
    CP51_VERIFIED_INPUT/          # 192-program selected bank used by build
    CP66_FINAL_PRESETS/           # 192 generated final JSON + CP66 QA
    CP66_RECONSTRUCTED_DSP/       # native C++ reconstructed DSP files artifact
    CP66_WINDOWS_BINARIES/       # tested .clap and .vst3 bundle + SHA256SUMS
    CP66_GENERATION_QA/          # independent generation-only QA
    QA/                          # native DSP, ASIO, CP49/51 output pair and source quality reports
    TARGET_MATCHER/              # optional 100MB Windows executable + recipes (if included)
  MANIFEST.json                  # inputs with source URLs/CI IDs and packaged file checksums
  SHA256SUMS.txt                 # portable file-by-file hashes
  PARAMETER_REFERENCE.csv        # HTML registry generated from canonical source
  PARAMETER_REFERENCE.md
```

The actual GitHub Actions packaging workflow is `.github/workflows/albedo-cp66-handoff.yml` and should create the archive after the documents are committed. **Only files present in the downloaded ZIP can be described as physically included**; the pinned artifact URLs remain a fallback if external downloads are unavailable. The repo contains all tracked source reconstruction scripts and the original CP13 source archive; third-party SDK code is fetched separately, not vendored.

## Critical external source/artifacts

| Item | Exact location | Purpose |
|---|---|---|
| GitHub repository (compiled code SHA) | https://github.com/uill12/Plugins-VST-s/tree/ec9141397bb64282e65fee1cb575cbfd10e38f38 | immutable source snapshot |
| Windows release CI | https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507 | 75-step successful build/test |
| CP66 native CLAP/VST3 | https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15268207587 | tested Windows binaries |
| CP66 final preset vectors | https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15267089666 | actual sound metadata compiled |
| CP66 reconstructed DSP | https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15267039880 | compiled-source audit evidence |
| CP66 generation-only QA | https://github.com/uill12/Plugins-VST-s/actions/runs/46156106142/artifacts/15267508642 | 192 leaves / 1,536 candidates / range QA |
| CP51 verified source input (original) | https://github.com/uill12/Plugins-VST-s/actions/runs/44835756139/artifacts/14679596543 | source bank reconstruction input |
| CP61 Hi-Fi test | https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15268187400 | 192-program automated source quality |
| CP58 ASIO buffer QA | https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15268262209 | 20 buffer/rate scenarios |
| CP60 source/FDN QA | https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15267954140 | DSP/CC0/FX provenance |
| CP49/51 output pair data | https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15267834358 | legacy 18,336 pairs, **not independent full CP66 timbre validation** |
| CP50 Target Matcher | https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15267949316 | inverse-tone matching tool, optional large executable |
| CP64R1 user-confirmed rollback | https://github.com/uill12/Plugins-VST-s/tree/b614eea22173e0db984e0a37e030240b487daed3 | preserve stable working release |

## External plugins and frameworks

| Dependency | Exact role | Inclusion status |
|---|---|---|
| **JUCE 8.0.17-security** | C++ GUI/host processor, VST3 and audio framework | Downloaded at build, **not bundled** (respect third-party license) |
| **CLAP JUCE extensions** | CLAP plug-in adapter, uses CLAP SDK submodule | Download at build with recursive submodules; freeze commit in future |
| **Microsoft WebView2 SDK 1.0.4258.31** | HTML runtime bridge, native DLL import headers/static loader | Download from NuGet; runtime installed separately on Windows |
| **MSVC 2022 + Windows SDK + CMake** | Windows x64 CLAP/VST3 compilation | Developer machine/runner, not packaged |
| **Python 3.12 / Node.js / Playwright** | deterministic preset data, source QA, GUI geometry and CI | toolchain dependency |
| **Steinberg VST3 SDK** | historical native-only branch reference | **not required** for current JUCE CP66 plugin |
| **RGNES Full DAW Engineer** | user's project-specific engineering and GUI/release method plugin | conceptual integration and `standards/` source included; private RGNES plugin code and installation **not included** |
| **TNSP / Concept Tree / Morph Tree** | in-project self-developed algorithm/method | scripts and method documentation included, not a separate runtime plugin |
| **Nereida Intrasynth** | source of arpeggiator lifecycle/pattern design reference | Albedo's implementation already integrated through CP58R4 etc; original Nereida project/plugin **not bundled** |
| **Bitwig Studio and ASIO4ALL** | target host and driver for required hands-on QA | external software, not bundled |
| **WaveEdit online, pinned CC0** | original selected wavetable source inputs | source hashes and build code included; independent original repository downloaded at rebuild |
| **Original 32-material PCM24 bank** | core native Albedo source bank, ID 0..31 | recreated deterministically from included original source archive/scripts |

**Zero-trust CC0/PD:** Accept only clear public-domain or CC0 material without custom licensing, login requirements or attribution dependencies. Source code dependencies (JUCE/CLAP/WebView2) have their own software licenses; preserve those licenses in any distribution as required. Do not imply they are CC0 audio samples.

## Source identity and pipeline

`SOURCE_LOCK.json` pins verified build SHA, CI IDs and external artifacts. The workflow packages the exact compiled commit using `git archive`, then adds these post-build handoff documents. This makes the included code reproducible **without incorrectly claiming the documentation-only handoff commits were the source of the compiled binaries**.

The compiled ZIP's internal `SHA256SUMS.txt`, native version metadata, binary exports, PCM24/CC0 resource signatures and CMake project define the artifact identity. GitHub-generated ZIP transport checksums may change if re-downloaded/repacked; preserve file-by-file hashes of extracted binaries.

## Restore when a source is missing

1. Get repository at build SHA `ec9141397...`.
2. Inspect `SOURCE/REPOSITORY_AT_COMPILED_SHA/build-sources/Albedo_CP13_CI_Source_NoBank.zip` and the complete Windows CI workflow.
3. Retrieve the **exact** CP51 original selected-bank ZIP and the original WaveEdit pinned revision; verify the source selection's SHA-256 manifest.
4. Execute the CI reconstruction in order and audit final source/preset JSON.
5. Reconfigure and rebuild MSVC, run ctest and check package binary symbols/hashes.
6. If any historical archive or source cannot be matched, mark the rebuild **blocked**; do not fabricate a substitute.

