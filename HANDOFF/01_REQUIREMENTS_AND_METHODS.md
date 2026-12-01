# 01 — AUTHORITATIVE BRIEF, CREATIVE METHODS, AND TRANSFORMATION CONTRACT

This handoff describes Albedo Quintessential Synth CP66 Experimental 1.0.66, source at build SHA `ec9141397bb64282e65fee1cb575cbfd10e38f38`, while preserving user-confirmed stable CP64R1.

## Current user requirements — authoritative wording and implications

**Principal rule:** **“Diversify according to good-quality possibilities that can render good-quality instruments.”**

This supersedes earlier attempts to either (a) preserve the source timbre at all costs or (b) maximize novelty/complexity at all costs.

### Root-first generative sound design

1. **Different source material types** are roots of a generative tree. Roots select acoustic/spectral material and identify promising functions/instrument types, *not* just names or oscillator parameters.
2. **Tone/timbre stays visible** in the space of possibilities: harmonic composition, fundamental-to-upper partial shape, formants, resonance/inharmonicity, onset, body, decay, motion and noise content characterize what a source can yield.
3. Roots branch into meaningful instrument functions and independently generative transformations: spectral contour, waveform shape, filtering/resonator architecture, excitation, register, articulation, modulation, source interactions, noise and effects.
4. Each preset is a **terminal selected result** of a significantly diverging branch, but uniqueness of its branch ID/parameter vector is not proof of audible distinctness.
5. **Generate high-quality candidates first**, evaluate tonal clarity, function, identity, playable register and production usability; favor diversity among good-quality results; regenerate/recombine weak or near-identical candidates.
6. **Simplicity is valid.** Clean, thin, minimal sounds can be excellent. No forced dense overtones, global saturation/chorus/reverb, four-engine layering, cellular motion, or noise.
7. **Noise must be intentional**: breath, short strike excitation, friction, microtexture, complex granular/spectral atmosphere where musically warranted, and no arbitrary permanent hiss. Maintain pitched anchors where instrument function requires pitch.
8. The same root may generate a radically different and successful instrument; source identity is a reference/feature, **not** a binding timbre-preservation constraint.
9. Keep one unified 192-preset bank categorized by name × family × instrument role; preserve host program IDs, names where applicable, octave distribution, automation and existing user programs.
10. Keep Albedo's organic/alchemical + bio-cyber-fluorescent-expanding-recursive-bouncy-neo-Renaissance/alternative-electronica identity without making presets all share the same harmonic “color.”
11. Musical references: Max Cooper **tonal instruments only** (exclude percussion and effects as timbre references), other named synth timbre sources as applicable. Capture *instrument timbre* rather than whole track or mix; do not reproduce copyrighted source audio.
12. Preserve all preexisting host/MIDI safety, sound quality and low-latency/realtime constraints.

### Do not do

- Do not turn the Concept Tree into merely an Atlas/preset-browser filter.
- Do not assert “192 studio-grade timbres” based on generated JSON, hashes or parameter distance.
- Do not add FM synthesis: the user explicitly removed FM.
- Do not force the arpeggiator ON for rhythmic presets; sync settings and stored values can be configured while disabled.
- Do not introduce runtime parameter IDs in metadata without registering in the native DSP, host state, GUI, migration and tests.
- Do not trigger full DOM rerender or resize the plugin UI on every change.
- Do not silently switch to the separate No-WebView2 native variant or change CLAP/VST3 IDs.
- Do not export newly acquired WAVs without strict CC0/public-domain and hash provenance.
- Do not overwrite CP64R1 working binaries or conflate historical “passed CI” with hands-on Bitwig/ASIO4ALL proof.

## Self-developed methods — definitions, implementations, and status

| Method | Precise meaning | Authoritative implementation/reference |
|---|---|---|
| **TNSP — Tone Network Similar Permutation / Concept Tree** | Analyze tonal material by attack, body, spectral partials, dynamic movement, texture and resonance; branch *permutative possibilities* and similarities; generate distinct candidates; compare/merge as a development-time creation method | `patches/cp51/`, `patches/cp59/`, `patches/cp65/retimbre_bioluminal.py`, `patches/cp66/*.py`, `CHECKPOINTS/ALBEDO_CP66_WOLFRAM_BALANCE_PLAN.md` |
| **Morph Tree / source-to-instrument possibility network** | Root sound types → instrument role → candidate excitation architecture → articulation/gesture → transformations → quality-selected terminal instruments. Can be used forward from source and backward from desired sound | `patches/cp51/`, `patches/cp66/root_materials.py`, `terminal_concept_tree.py`, `quality_candidates.py` |
| **Inverse tonal reconstruction / Target Matcher** | Describe target tonal shape and map back to suitable waveform, excitation, filters and param combinations; no cloning a whole artist mix | `Albedo-JUCE-Native/tools/target/`, `patches/cp50/`, GitHub CI artifact `Albedo_CP50_Target_Matcher_Windows_x64` |
| **Preset-against-preset permutation** | Treat two existing patches as separate source branches; analyze complementary partials, envelope and roles, then generate new candidates instead of averaging arbitrary values | TNSP method specification, CP51/CP65/CP66 scripts; audio-quality completion still pending |
| **Root source material taxonomy** | Fundamental, low harmonic, vocal/formant, acoustic/modal, metallic/spectral, digital/inharmonic, evolving/granular, stochastic; source features guide candidate search | `patches/cp66/root_materials.py`; 24 selected WaveEdit/CC0 tables plus native methods |
| **Variable-complexity terminal synthesis** | Intentional 1/2/3/4 active generator paths; simple source may enrich, complex source may simplify; unused generators power off | `patches/cp66/terminal_concept_tree.py`, `quality_candidates.py`, `audit_integrity.py` |
| **Conscious stochastic excitation** | Noise is an audible supporting method (ID 6) when musically useful, with pitched core for tonal roles; avoid assigning noise to muted C/D | `patches/cp66/terminal_concept_tree.py`, `timbre_identity.py`, `audit_integrity.py` |
| **Wolfram per-preset method** | Deterministic elementary cellular rules 30/90/110/150 seed per patch for spectral/motion variations, plus separate arpeggiator character; fixed pitch root and note ownership | `patches/cp66/wolfram_generate.py`, historical `patches/cp58r4-arp.patch` |
| **Adaptive parameter topology** | Transform native oscillator/level/filter/ADSR/modulation/FX values; power off unnecessary modules; preserve registered IDs and host automation | `patches/cp66/quality_candidates.py`, `normalize_registered_ranges.py`, `audit_integrity.py` |
| **Two-stage quality-first candidate search** | Generate 8 × 192 proposals; screen by **uncalibrated parameter proxy** first, choose structural novelty only among near-equivalent proxy candidates; does not evaluate real audio quality | `patches/cp66/quality_candidates.py`; audible quality remains to be tested |
| **Deterministic provenance + source SHA gate** | Recreate source/sample selection from pinned archive and original WAV SHA-256; reject mismatched source, never replace with similar license | `patches/cp59/build_waveedit.py`, `patches/cp59/concept_tree_selection.json`; CI original-source SHA checks |
| **Morph-granular WaveEdit synthesis** | 24 tables × 64 frames, 8 mip levels, derived 48-cycle granular material with stable MIDI-note pitch; RCDATA 103; preserve original PCM24 32-material bank RCDATA 102 | `patches/cp59/`; native `vitriol_dsp.cpp` reconstructed in CI |
| **Four-source interdependence / Syzygia** | Reciprocal source coupling and shape/morph relationships rather than four unrelated parallel oscillators; deliberately variable audible energy | DSP/GUI around native source and `2200..` coupling; CP65/CP66 balance; measured per-engine energy remains TODO |
| **Alchemical process design** | Calcination, Dissolution, Separation, Conjunction, Fermentation/Putrefaction, Distillation, Coagulation inform creative signal transformation and GUI vocabulary, **not** a claim all seven are independent runtime effects | Albedo concept / RGNES GUI standards; native synthesis and FX architecture |
| **Realtime DSP cache/region scheduling** | Cache filter/gain/envelope/spectral values at appropriate processing rates, reduce per-sample transcendentals, preserve audible character and MIDI sample positions | CP18 optimization, CP53, `patches/cp58_realtime_cache.py`, historical CP58 report |
| **Hi-Fi reconstruction / bounded oversampling** | High-resolution oscillator interpolation/anti-aliasing, AUTO oversampling, bounded buffers, exact host sample rate compatibility | CP18R2/R3/R4, CP36, CP53/58; Windows native tests |
| **Output protection/lookahead** | Fixed ~63-sample output guard in relevant builds, host-reported latency, avoidance of clipping/denormals; not a substitute for driver latency diagnosis | `Albedo-JUCE-Native/Source/AlbedoOutputGuard.hpp`, CP53/CP61 documents |
| **Eight-line stereo Householder FDN** | Hi-Fi reverb; ADAA saturation, phase-accumulating chorus, four-stage diffusion; runtime-safe incremental FDN clearing avoids unbounded full-buffer wipe | `patches/cp60/apply_user_refinement.py`, `apply_further_fx.py`, `CHECKPOINTS/ALBEDO_CP60_FDN_EFFECTS_INTEGRATION.md` |
| **Space/Mix reciprocal FX modulation** | Common modulation destination drives appropriate chorus/reverb/diffusion amounts with enabled-state/bypass preservation and no unnecessary IDs | `patches/cp60/apply_further_fx.py` |
| **MIDI ownership and stale-note recovery** | Exact CLAP note ID first; otherwise oldest outstanding matching pitch; channel-local sustain/reset; state reset after genuine idle/transport events; do not timeout legitimately held notes | `patches/cp61/apply_note_ownership.py`, CP64 MIDI idle guard, CP61 documentation |
| **Nereida-derived Wolfram arpeggiator lifecycle** | Held-note index choice, Wolfram patterns, PPQ/host/free time, 4–16 step gates, named character and time signature; note-on/off event ownership remains deterministic | `patches/cp58r4-arp.patch`, `patches/cp62/remove_arp_velocity_accents.py`, CP57/64 tests |
| **RGNES Full DAW Engineer** | Shared engineering standard: preserve unique visual/sonic identity; exact HTML↔native control parity, no full repaint, verified Windows builds, QA evidence/checkpoint metadata, stable rollback and archive sync | `standards/` (included in source), project-specific installed RGNES plugin if available; **private plugin implementation is not inside this repo** |
| **Responsive WebView2 source-of-truth GUI** | One canonical horizontal HTML design, JUCE 8 WebBrowserComponent/WebView2, native fallback; update only affected elements and state; mousewheel on knobs; no overlay or container resize regressions | `ui/Albedo_CP30_CP22_Landscape_3x2.html`, `Albedo-JUCE-Native/Source/AlbedoWebViewEditor.cpp`, `Assets/*.js`, `standards/` |
| **Asset/GUI/DSP release triad** | Native preset headers and embedded HTML catalog must derive from *the same final metadata*; regenerate before final CMake configure and compile; hash/CI gate verifies end result | `.github/workflows/albedo-cp51-morph-tree-windows.yml`, `patches/cp65/unify_atlas.py`, `patches/cp66/audit_integrity.py` |

## Current CP66 generation pipeline (actual)

Input: pinned CP51 selected 192 programs and original 32 PCM24 materials; licensing-approved WaveEdit selection.
Sequence after prior source/patch recovery and native DSP reconstruction:

```text
CP51 bank (192 stable program IDs) -> refine_registers
-> CP59 augment_presets (selected CC0 WaveEdit 63 variations)
-> CP60 rebalance_fx
-> CP65 retimbre_bioluminal (192 creative revoicings)
-> CP66 root_materials (8 source types, selected table provenance)
-> CP66 wolfram_generate (rule/motion/arp character)
-> CP66 balance_generators (initial source balance)
-> CP66 terminal_concept_tree (role, excitation, gesture, complexity, deliberate noise)
-> CP66 quality_candidates (8 proposals per program: 1,536)
-> CP66 timbre_identity (source-aware possibility metadata, **not** rigid preservation)
-> CP66 sync_ui_schema (native material index 0–55 in HTML)
-> CP66 normalize_registered_ranges (native min/max/stepped; 181 corrections / 169 presets)
-> CP66 audit_integrity (192, source ON flags, noise, pitch, namespace, FX, hosts)
-> generate three native program headers and the unified HTML catalog
-> reconfigure CMake against final assets
-> Windows CLAP/VST3 compilation, CTest, exports and artifact
```

No additional *runtime* synthesis parameter IDs were required by CP66. The native registration and WebView2 bridge remain authoritative. Do not introduce a fake parameter in JSON to “add a feature.”

## Validation quality hierarchy

1. **Parameter validity** — meaningful bounds, compatible host IDs, finite values, no inactive/phantom source.
2. **DSP validity** — sound actually renders, correct pitch/voice count, note-offs/releases, no aliasing/clipping/pops.
3. **Instrument quality** — useful attack/sustain/release and register, tonal center, dynamic control, balanced loudness, low noise where appropriate.
4. **Perceptual diversity** — compare log-mel/MFCC spectral envelope, harmonic-to-noise ratio, formants/centroid/flatness, temporal envelope and dynamic motion; avoid near duplicates. Parameter-distance alone cannot pass this gate.
5. **In-DAW approval** — long-lived Bitwig sessions, ASIO4ALL, idle first note, 88.2 kHz, arpeggiator timing, host sync, automation and preset browsing.

**Current status:** #1 source integrity and automated parts of #2 passed in Windows CI. Full #3, #4 and #5 are not established by the proxy ranker or historical CP49 output-pair test.

