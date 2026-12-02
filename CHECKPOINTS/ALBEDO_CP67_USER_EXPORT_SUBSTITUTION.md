# Albedo CP67 — User Figma/export integration and authorized sound substitution

**Date:** 2026-12-01 (Brazil). **Status:** CP67 is the user-authorized source and sound-design checkpoint. Windows CLAP/VST3 is *not yet certified* by this document: require actual GitHub Actions success and published artifacts before claiming native build. **Branch:** `albedo/cp67-figma-substitute-integration`, parent exactly user-confirmed Windows-CI-built CP66 source `ec9141397bb64282e65fee1cb575cbfd10e38f38`. Preserve CP64R1 user-confirmed stable source `b614eea22173e0db984e0a37e030240b487daed3` and CP66 Windows build.

## Authority and contents

User supplied `CP67_GENERATED.zip` and explicitly instructed: *“substitute the sounds anyway, this is a valid checkpoint. integrate its developments, for it has full weight.”*

The actual zip is not a complete Figma editor project; it has real CP67 native DSP C++ and headers, three JSON banks of 64 programs each (192 indexed programs), three compiled constexpr bank headers, a 231-parameter descriptor schema, 384 original 192-pair CP66/67 MP3 reference audios, an HTML A/B audition interface and original selection/render QA reports. All 18 source/text assets were losslessly stored under `patches/cp67/payloads` as zlib+base85 with `payload_manifest.json` and exact original file SHA256; `patches/cp67/unpack_cp67.py` verifies and restores them without loss.

This source adds 4 host controls: 4004 Wolfram Rule (0–255), 4005 Cellular Seed (0–255), 4006 Cellular Spectrum (0–100), 4007 Cellular Glide (0–100), to the 227 pre-existing parameters. The CP67 C++ is the actual synthesis source: it contains per-voice smoothed cellular masks, stretched partial phases, two-head material readers and genuine sub-octave tracking. The 192 CP67 programs are authoritative, not overwritten by later CP66 generator passes.

## Missing materials and substitution (explicitly user-authorized)

The uploaded `RESOURCE_SHA256SUMS.txt` references `cp67_materia.vtrb`, `cp67_waveedit.albw`, `legacy_pcm.vtrb` and `legacy_waveedit.albw` that are **not contained in the uploaded archive**. Substitution does not imply reproducing their missing SHA or exact original timbre.

A deterministic script `patches/cp67/tools/regenerate_cp67_resources.py` synthesizes structurally compatible **new original materials** using a root/timbre concept tree: fundamental, warm, acoustic, formant, metallic, digital, granular and stochastic/resonant source possibilities. These are generated, not taken from other copyrighted sample libraries.

- `cp67_materia_SUBSTITUTE.vtrb` → 32×96kHz PCM24 source bank (VTRB1), 20,712,980 bytes, SHA-256 `10cb6a6d2d8237d12b03cc7fcbe451fb4c324792ad68393cdbf8a6ae784e6496`.
- `cp67_waveedit_SUBSTITUTE.albw` → 24 tables / 64 frames / 8 mip levels with 24 grain sequences (ALBWT59), 6,881,308 bytes, SHA-256 `1707ca6026d62773be64764a3e27af4f628d06ef63a849a5f0b6598c8cb15f09`.
- Generator writes `CP67_SUBSTITUTION_MANIFEST.json`; material hash mismatch against missing originals must be stated in every release manifest.
- Windows CMake still embeds as `Albedo_Materia32_PCM24_96k.vtrb` and `Albedo_CP59_WaveEdit_MorphGrain.albw`, matching DSP resource type, but the actual bytes and source content are CP67 **substitutes**.

## Integration

The exact user C++ and bank files are restored, then `patches/cp67/apply_cp67.py` runs **after** historical CP66 reconstruction and source verification but **before final CMake configure**. It replaces the DSP and 192 preset headers/JSON together, installs replacement resources, updates native CMake project version to **1.0.67**, merges the four new parameter definitions into the existing HTML canonical registry and adds `patches/cp67/cp67_cellular_controls.js`.

The GUI module uses native JUCE `albedoMessage` events (`begin`, `param`, `end`) and `albedoUpdate` host synchronization. It inserts four interactive rotary knobs in the Cellular/Motus section, updates only affected control values and does not rerender the entire page. It preserves native plugin IDs, existing RGNES visuals, preset browser, and MIDI/ARP state contract. New parameter IDs appear in DSP `Synth::descriptors()` so the JUCE wrapper registers them as normal host-automatable parameters.

`.github/workflows/albedo-cp67-substitute-windows.yml` creates the Windows x64 CLAP and VST3 at version 1.0.67, with verified original-source SHA, regenerated resources, CMake final refresh, CTest, export symbols, binary hashes, and experimental release metadata. Historical CP66 baseline must not be overwritten.

## Real executed audio QA vs reference QA

**Executed offline, native CP67 C++ with new substitution assets:**

- C++20 source compilation on Linux succeeded.
- 264/264 MIDI DSP note-on/release regression cases passed at 44.1/48/88.2/96kHz and across 192 programs in the tested 48k scenario; finite audio and clean note ownership in harness.
- 48/48 12-note chord tests passed (48 and 88.2kHz); largest observed raw chord peak `0.60044`; no NaN, clipping or stuck notes in these controlled cases.
- Actual CP67 DSP rendered all 192 programs for 0.7 seconds at 48 kHz C4 velocity .75. No silent or clipped outputs in that sweep. Median nearest timbral feature distance of `1.8472` is **relative to its feature extraction/scaling method**, not an absolute perceptual quality threshold.

**Do not transplant old QA results:** CP67 original user A/B MP3 material and `qa/CP67_vs_CP66_Rendered_QA.json` came with the missing original resource bank and may have 176/192 chord peaks above +2dBFS. Its reported diversity and clip rates **do not describe the new substitute banks**. New offline QA supports controlled cases only; full Windows JUCE rendering/Bitwig host confirmation remains separately required.

## RGNES

The user's private `rgnes-gui-engineering` plugin (ID `plugins_6af97c4f3ef881919ff81384b9fad5ea`) was **successfully updated and verified** to v2.5.5, with `rendered-instrument-quality` skill and CP67 case study. It adopts rendered-quality-first parameter-search, role-appropriate source substitution provenance, A/B evidence, preservation of nonidentical generator spectra, explicit build vs in-host distinction. Plugin source overlays are not required to compile JUCE; RGNES project standards remain used automatically.

## Release blockers and QA

Keep CP67 an experimental valid checkpoint. Verify Windows build/exports with **actual** CI evidence and stable SHA. Run real Bitwig at 44.1/48/88.2/96kHz; idle→first note-on/off, CC64 and repeated same-pitch, 12+ voice polyphony, arp 110 BPM / 1/16, VST3 and CLAP, interface parameter gestures/automation, GUI resize, CPU and ASIO4ALL. Audition all 192 sounds with the **substituted** resources across registers, velocities and actual musical roles.

**Local source+audio integration ZIP** `Albedo_CP67_Source_Sounds_QA_RGNES.zip` (~54 MB, verified extracted ZIP; SHA256 `ebbd8441d9000902aea3381c85707d6e77428e7da7583423a954029ed13931c8`) includes source, substituted resources, 192 new WAV auditions, test harnesses and RGNES plugin overlay. (The ChatGPT sandbox file is not automatically mirrored in GitHub.)
