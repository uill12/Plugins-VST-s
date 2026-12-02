# Albedo CP68 — Timbre Selection Influence Map

## Current creative directive

**Excluded from preset generation:** Baroque musical influence. Do not use Baroque arrangement, ornamentation, instrumentation, harmonic language, or historical aesthetics as a criterion for selecting material or shaping Albedo instruments. Previously used epoch-related descriptive preset names, if present, are names only and not generator instructions. This change is prospective and does not silently rename user programs or alter their host indices.

**Authoritative selection principle:** Diversify according to good-quality possibilities that can render good-quality musical instruments. Prefer rounded, playable, rich and distinct sounds with controlled upper-frequency brightness. Never force every result to sound dense, dark or alike.

## A. Actual current CP68 *programmatically applied* reference hierarchy

| Influence | Relative conceptual priority | What it contributes | Current implementation |
|---|---:|---|---|
| **Iridescent Systems** | **55% — priority** | Layered harmonic color, controlled luminous shimmer, synthetic expressiveness, subtle spectral expansion and articulation | Same-role donor for generator-specific character values, morphing/mix parameters (2000, 2100), portions of filters/cutoff and reverb (5004) |
| **Subterranean Matter** | **27%** | Low–mid-frequency body, resonant depth, fuller sustain, damping, softened ringing and rounded presence | Same-role donor for 2101, ADSR sustain/release 3102/3103, filter resonance 3001/3004, diffusion 5006 |
| **Cellular** | **18%** | Living temporal variation, recursive behavior, spectral movement, animated transitions rather than static bright harmonics | Same-role donor for 4006 Cellular Spectrum, 4007 Cellular Glide, 4001 motion depth |

**Weights are design priorities, not literal amplitude mixing coefficients**. The CP68 generator uses *individual per-parameter interpolation strengths*, chosen by the synthesis method, donor, candidate variation and the original preset's purpose. The original method, material identity, program name/slot and MIDI/ARP ownership remain in place.

16 Iridescent Systems, 16 Subterranean Matter and 8 Cellular presets are unchanged **reference material**. The other 152 program settings were rebuilt and tested. Prioritizing Iridescent does not mean copying its timbre onto every preset.

## B. Underlying sound-source influences

These are material/physics/architecture categories, not artistic-era references or borrowed copyrighted recordings:

- **Fundamental, sparse and low-harmonic** — useful for clean, rounded playable cores, especially bass, keys and leads.
- **Acoustic/modal/wood/resonant** — excitation, damped vibration, struck/plucked articulation and natural decay.
- **Vocal/formant** — shaped resonant spectra and expressive envelope motion without static generic saw-like coloration.
- **Metallic/spectral** — partial separation, bell/glass brightness and inharmonic accents with controlled sharpness.
- **Digital/inharmonic/phase-shaped** — crisp alternative-electronic, chiptune and cyber textures without alias-driven harshness.
- **Granular/evolving** — temporal deformation and textural movement, including stable pitched granular sounds.
- **Stochastic/noise excitation** — short breath, friction or textural attack where musically useful, never continuous noise imposed on all instruments.

The CP67 substitute-bank generator supplies 32 PCM materials and 24 WaveEdit-style wavetable/granular resources from deterministically synthesized and documented source categories. These are original **substitutions**, not missing original CP67 materials.

## C. Wider musical and aesthetic direction

**Active aesthetic goals:** electronica/experimental electronic timbres, alternative electronica, organic–cyber and progressive synthetic movement, smooth high-fidelity tone, rounded physical weight, atmospheric development, playful pulses/elastic articulation, controlled luminescent spectral color.

**External artistic listening reference established for Albedo:** Max Cooper — use **tonal instruments only** as timbral references, isolating percussion, arrangements and effects. No artist recordings are used directly by CP68's parameter generator, no artist-specific numerical weights exist, and the method does not claim to reproduce a track, mix or proprietary synth patch. Influences used in *other* projects (e.g. Nereida/Ankarana) should not silently be elevated to Albedo control weights unless explicitly transferred.

## D. Instrument function determines transformation

Preserve the 8 roles Bass, Lead, Pad, Pluck, Keys, Percussion, Drone and Texture. Different roles have different tolerances for bright spectral content and resonant attacks, not one global low-pass threshold. CP68's candidate generator uses independent tonal-body, timbre and envelope changes and role-specific brightness scoring targets. For example: gentle low-end body in Bass, clear but nonpiercing articulation in Lead/Pluck, sustained rounded color in Pad/Drone, short-defined excitation in Percussion, and spectral complexity with no constant hiss in Texture.

**The actual code path:** `patches/cp68/regenerate_warm_iridescent.py` chooses same-role donors from the three families, creates four sonic candidates per nonreference patch, renders 608 outputs through the CP67 native DSP, and measures high-band (>4.4kHz) energy, presence (2.3–7.8kHz), RMS/body, crest/peak, and spectral-change signature. `patches/cp68/soften_outliers.py` generated a further 60 candidate renders to soften 15 harsh outlier programs. The selected 152 updates are stored in `patches/cp68/cp68_warm_branch_patch.json`.

## E. What determines selection versus what is a useful reference

1. **Potential**: Can this source/method combination generate a useful musical instrument for its role?
2. **Sound structure**: Does it retain body, a useful harmonic color, controlled excitation, playable envelope, and expressive movement?
3. **Measured quality**: Avoid clipping, silence, excessive high-frequency concentration or narrow ringing; preserve output and transient strength.
4. **Diversity**: Favor nonredundant terminal character, but not at the cost of weaker instruments.
5. **Human audition and host QA**: Compare at multiple pitches, velocities, polyphony and Bitwig/ASIO4ALL. The C4/C5 rendered tests are objective **checks**, not final proof of artistic quality.

## Verified CP68 progress and caution

For 152 regenerated programs, native rendered C4 comparisons reduced mean energy above 4.4 kHz from ~7.80% to ~4.04% after outlier refinement. C5 comparison reduced mean from ~13.05% to ~8.03%. Reference-family settings remain intact. These frequency ratios are screening measurements, not universal perceived-harshness ratings or proof that every preset is musically ideal.

CP68 Windows x64 CLAP/VST3 successfully compiled in GitHub Actions run `46847910242` (79 passed steps). No manual Bitwig/ASIO4ALL or full blind listening acceptance has been recorded. Keep CP64R1 user-confirmed stable and CP67 predecessor rollbacks intact.
