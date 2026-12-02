# Albedo CP68 — Warm Iridescent Systems / Less-Strident Presets

## Authoritative design correction

The user requested that **Iridescent Systems** be the priority reference and **Cellular** plus **Subterranean Matter** provide the complementary sonic traits for regenerating other preset families. Subsequent correction: **"tenda os sons para serem menos estridentes"** (favor less piercing/strident final instruments).

**Do not maximize brightness, spectral complexity or harmonic density** as a substitute for excellent musical instruments. Preserve audible shimmer, variation, low/mid-frequency body, clean transient definition and musical function. The root-family proportions (55% Iridescent, 18% Cellular, 27% Subterranean) are **creative guidance weights**, NOT literal audio mix gains.

## Verified native DSP implementation

- Reused the **original CP67 C++ synthesis engine and user-authorized CP67 substituted sound banks** unchanged.
- Preserved the 40 root references (Iridescent Systems 16, Cellular 8, Subterranean Matter 16) and all 192 preset names, slots, family/role identities, MIDI, host parameter IDs, pitch and arpeggiator states.
- Regenerated the other **152 preset vectors**, incorporating method-aware timbral color, motion and resonance. Avoided unrelated method substitutions.
- Rendered 4 candidates per edited preset (608), selected using **actual CP67 DSP audio** high-frequency/presence energy, body RMS, clipping/crest and spectral change, instead of a purely numerical parameter score.
- Rescued 15 particularly aggressive programs with 4 additional topology alternatives each (60 candidate renders); 668 total evaluated candidate renders.
- Evaluated WAVs at C4, MIDI velocity 0.75, 48 kHz and 0.7 s length, including onset, sustain, release.

| Measured attribute — 152 regenerated presets | CP67 before | CP68 final |
|---|---:|---:|
| Mean spectral energy ratio above 4.4 kHz (relative 110 Hz–19 kHz) | 7.798% | 4.0418% |
| Presets exceeding 25% high-frequency spectral energy | 14 | 5 |
| Number of regenerated preset programs | — | 152 |
| Preserved reference presets | 40 | 40 |

Measured relative high-frequency energy reduced about **48%** on average. This statistic is a screening metric **not** a listening-based universal threshold of harshness.

## Additional executed native regression

- 192 final 0.7 s WAV audition files generated; no silent or clipped outputs in these renders.
- **264** native single-note MIDI DSP cases across 44.1, 48, 88.2 and 96 kHz; all finite, all released, 0 failures.
- **48** native 12-note chord cases at 48 and 88.2 kHz; 0 nonfinite and 0 stuck active voices; maximum peak 0.603629.
- All 192 factory header program slots regenerated and **C++20 header compilation passed**.

## Reproduce in Windows JUCE build

The build branch `albedo/cp68-iridescent-warm-recombination` contains:

- `patches/cp68/cp68_warm_branch_patch.json`: immutable per-program original CP67 override SHA-256 and exactly measured parameter changes for 152 programs.
- `patches/cp68/apply_cp68.py`: applies changes **after CP67 source and preset import**; verifies every original CP67 program hash, all 231 native parameter descriptors and 40 unchanged roots; regenerates headers; updates CMake version to 1.0.68.
- `patches/cp68/emit_cp68_headers.py`: native constexpr factory header emitter.
- `patches/cp68/regenerate_warm_iridescent.py`, `soften_outliers.py`: quality-first generation and outlier recovery.
- `patches/cp68/qa/`: actual render-based candidate and outlier reports.
- `.github/workflows/albedo-cp68-warm-iridescent-windows.yml`: original CP67 Windows reconstruction, CP68 stage before final CMake configure, native CLAP/VST3 compilation, test and artifact.

**Do not run CP66 source-generation passes after CP68 overlay.** Keep CP67 resource substitutions and 40 root programs unchanged.

## Important unverified acceptance gates

The local objective renderer measures one C4 example at 48 kHz; musical harshness varies across pitch, note velocity and real speakers. Compare higher octaves and instruments at realistic velocities, sustained 12+ voices, ASIO4ALL buffer/CPU and Bitwig idle-note/arp 110 BPM 1/16 timing before promoting CP68. A green Windows compilation is not a substitute for human audition.

Preserve CP67 verified Windows release and the **user-confirmed stable CP64R1** as rollbacks.

## Additional multi-register and native-voice QA (2026-12-02)

A second 192-program render at **C5 / MIDI 72** (0.7 s, velocity 0.75, 48 kHz) compared CP67 versus the regenerated CP68 bank using the **same actual C++ DSP and substituted resources**:

| C5 measure for the 152 regenerated programs | CP67 | CP68 |
|---|---:|---:|
| Mean relative upper-frequency energy | 13.052% | 8.0287% |
| Above 25% high-frequency ratio | 28 | 14 |
| Silence/clipping in all 192 output WAVs | — | 0 / 0 |

Root-reference parameter values remain identical across all 40 reference programs; C5 spectral measurements of those original programs agree within `1e-5` ratio (floating-point/TSV serialization).

Furthermore, **264 native single-note cases** passed (44.1/48/88.2/96 kHz) with all finite audio and all released voices; **48 twelve-voice chord cases** passed at 48 and 88.2 kHz with no stuck voices, nonfinite audio or clipped samples. Maximum chord peak observed: `0.603629`.

These gates are objective tests, not user listening approval. The upper register has comparatively more energy above 4.4 kHz; some bright/textured material remains intentionally present. Do not remove that expressive range by blindly applying the same lowpass cutoff across every preset family.
