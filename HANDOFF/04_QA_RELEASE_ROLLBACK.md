# 04 — QA LEDGER, OPEN ISSUES, RELEASE GATES AND ROLLBACK

## Verified state as of handoff (2026-12-01)

**Exact built code:** `ec9141397bb64282e65fee1cb575cbfd10e38f38`.  
**GitHub Actions Windows run:** `46156443507`, **SUCCESS**, completed 2026-11-28 15:03:17 UTC, **75 of 75 job steps successful**.  
**Generation QA run:** `46156106142`, **SUCCESS**, 192 final metadata records accepted.

| Gate | Evidence | Status and scope |
|---|---|---|
| CP66 192 preset generation | 1,536 generated candidate vectors; 192 final leaves; 8 root types; source/provenance and instrument role metadata | **Passed as code/data generation**, not listening |
| Parameter integrity | Native/GUI ranges, stepped enums, real source ON flags, source table IDs, noise/tonal core and original IDs; 181 corrected values in 169 presets | **Passed generated-data QA** |
| Windows x64 native compiler | JUCE/MSVC Release targets `AlbedoNative_VST3`, `AlbedoNative_CLAP`, other test targets | **Compiled successfully** |
| CTest/native exports | `ctest -C Release`, `clap_entry`, `GetPluginFactory`, PE resource hashes, WebView2 host fit, VST3 strict JSON | **Passed Windows CI** |
| 192-program HiFi/MIDI test | `AlbedoCP53VoiceHifiTest.exe`, report artifact `Albedo_CP61_HiFi_192_Programs_QA` | **Passed automated test**; still need human review |
| Host buffer/sample rates | `AlbedoCP58AsioBlocks.exe`, 20 scenarios, 64–1024 buffers, four rates | **Passed simulated/native test**, not actual ASIO4ALL runtime |
| CP49/CP51 rendered preset comparison | `AlbedoShapeAudition.exe` / `cp49_compare_shapes.py` 18,336 pairs; report named `Albedo_CP51_192_Output_Pairs` | **Passed historical shape-audition checkpoint**. **Not evidence** of comprehensive CP66 endpoint spectral quality |
| Target Matcher executable | PyInstaller and target reconstruction checks; `Albedo_CP50_Target_Matcher_Windows_x64` artifact | **Passed CI packaging** |
| Compiled Windows distribution | Artifact `Albedo_CP66_Experimental_Windows_x64_CLAP_VST3`, ID 15268207587, approx 98 MB; SHA256SUMS and CP66 provenance inside package | **Published** |
| Bitwig in-host live audio | Real Bitwig+ASIO4ALL, note staleness, idle reentry, GUI automation | **NOT verified by CI** |
| User confirmation | User listening/sonic usability and approval of CP66 | **Not given; remains experimental** |

**Do not collapse “tested compilable” into “accepted studio-quality instrument.”** In the last build, all automated CI stages passed but full CP66 timbre human/perceptual assessment is still necessary.

## User-reported recurrent problems and regression matrix

| Case | Required procedure | Acceptance |
|---|---|---|
| **Idle → next MIDI note sticks** | Open Bitwig; leave Albedo with no MIDI input for prolonged period; then play/stop note; repeat at 44.1/48/88.2/96 kHz, arp OFF and ON | Every Note Off releases the correct voice; no DAW restart/preset toggle needed |
| **Arp off, 1ms Attack, audible strike late** | Single Albedo instance in empty Bitwig project; compare host MIDI timestamp to returned PCM; measure host reported 63 samples output guard vs ASIO driver latency | No unexplained synth-side onset delay; avoid changing MIDI time artificially |
| **Arpeggiator 1/16 seems slow at 110 BPM** | DAW host sync ON 110 BPM, division 1/16, selected time signature, length 4–16, step gate; compare exact output event positions, pause/resume and host seek | Correct musical division and timing, no double clock divisions |
| **Sustain/chord stuck after preset change** | 12-voice or higher chord and sustain CC64; release notes, toggle preset, reset CC121/123, repeat with same pitch across channels and note IDs | No orphan voice/pedal state; no frozen audio callback |
| **ASIO4ALL crackles/CPU high** | Profile at 64/128/256/512/1024 buffers; 44.1/48/88.2/96, 12-voice dense patch, effect tails and arpeggiator; compare native ASIO driver | No underrun at target playable loads; optimize without removing texture/Hi-Fi |
| **88.2 kHz crash/no audio** | Automate sample-rate changes between sessions and long-held notes; verify resource indexing, oversampling path and reset state | No crash, NaN/Inf, silent voice or stuck tail |
| **GUI relayout/preset browser resize** | Change any knob and preset repeatedly; resize host in multiple aspect ratios; scroll/drag controls and browser; inspect WebView2 visual parity | No full document rerender, clipping, wrong font, lost hit testing or window jumping |
| **Distinctness insufficient** | Render all 192 *actual CP66 compiled* programs with standard pitches, velocity, sustain and release. Calculate harmonic envelope/MFCC/spectral centroids/flatness, RMS and temporal variation; listen blind | No high-similarity pair without intentional musical function; sparse and dense roots both represented |
| **Noise timbral wash** | Solo noise engine and tonal core across root types; compare spectral energy and excitation duration | Noise only when intentional; minimal/clean instruments remain clean |
| **Generator dominance** | Solo each source, capture per-engine RMS/energy and full mix, audit phase masking and compressor/FX contribution | Source balance reflects intended role, not just nominal percentages |

## Future work priorities, not unverified claims

1. **Highest priority:** CP66 actual rendered-audio sweep from final compiled plugin—quality and perceptual contrast of the 192 terminal timbres. The existing CP49 shape test is not a substitute for this.
2. **Second:** long-idle and live host Bitwig/ASIO4ALL note ownership; gate at 110 BPM 1/16; sustained chords, channel/ID edge cases, 88.2 kHz and CPU.
3. **Third:** per-engine measured energy calibration instead of percentages, feedback into quality-first TNSP generation.
4. **Fourth:** modest GUI consistency work only if live parity tests reveal it; avoid redesigning the established interface.
5. **Fifth:** broaden source pool only after legal verification (CC0/PD), measured utility and independent timbre range are demonstrated.

## Release/rollback procedure (RGNES standard)

- **Never replace CP64R1** unless user explicitly approves a newly validated successor.
- Tag a new experimental checkpoint **separately**; preserve source revision, build date, plugin version, host plugin IDs, GUI variant, input source/archive SHA, sample bank provenance, native CI run, source binary checksums, QA artifacts.
- Do not promote based solely on proxy score. Require Windows CLAP/VST3 compiled artifacts, all native CTests, actual sound rendering/measurement, host/driver tests, manual musical audition, GUI and MIDI note lifecycle.
- Store independently a `SHA256SUMS.txt`, explicit artifact ZIP SHA and `CPxx_PACKAGE_QA.json` from tested build. GitHub Actions ZIP retention is finite.
- Upload only completed/verified distributions to the correct project Drive location; verify destination existence/checksums. Source and release builds belong in GitHub according to RGNES delivery policy. No blind overwrites or unsupervised release promotion.
- Existing release-sync automation (if connected) is a monitoring/synchronization workflow, **not** evidence of file upload or test success.
- Preserve user imported patches and archived sounds when migrating category browser; do not silently delete them.

## Evidence references

- Final successful Windows run: https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507
- Compiled CLAP/VST3 archive: https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15268207587
- CP66 final 192 parameter banks: https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15267089666
- CP66 reconstructed DSP source: https://github.com/uill12/Plugins-VST-s/actions/runs/46156443507/artifacts/15267039880
- CP66 Linux generation/structural QA: https://github.com/uill12/Plugins-VST-s/actions/runs/46156106142
- CP61 MIDI onset/release evidence: `CHECKPOINTS/ALBEDO_CP61_MIDI_ONSET_SAFETY.md`
- CP59/60 source + FX evidence: `CHECKPOINTS/ALBEDO_CP59_WAVEEDIT_CONCEPT_TREE.md` and `ALBEDO_CP60_FDN_EFFECTS_INTEGRATION.md`
- CP66 prompt-vs-response audit: `CHECKPOINTS/ALBEDO_CP66_PROMPT_RESPONSE_AUDIT.md`. **Its old “CI pending” paragraph is superseded by successful run 46156443507**, not the other caveats.
- CP64R1 stable source SHA: `b614eea22173e0db984e0a37e030240b487daed3`.

