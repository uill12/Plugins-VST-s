# Albedo CP69 — Tonal Sound Sculpting, Orchestral Physical Models, Bounce & Delay

**Date:** 2026-12-02. **Status:** experimental CP69 source revision; Windows native run separately checked in CI. **User direction:** Max-Cooper-like *enabling sounds* are a **major** tonal reference; acoustic and physical sound materials preferentially reference orchestral instruments; plucks should bounce; **chorus must be replaced by delay**. Baroque influences are excluded.

## Major aesthetic influence — spectral/melodic electronic synthesis

The Max-Cooper-like direction is **high priority**, guiding evolving pitched synth bodies, expressive micro-detail and semi-generative spectral movement. It does not use music recordings, cloned presets or source audio from Max Cooper. Its musical interpretation is informed by his publicly discussed semi-generative, granulized and spectral methods and should not reproduce a particular track. Percussion and mix FX are not used as the reference for tonal instruments.

The existing CP68 source hierarchy remains important: **Iridescent Systems** supplies harmonic color; **Subterranean Matter** supplies weight and rounded sustain; **Cellular** supplies motion. These are not literal amplitude mixture coefficients. CP69 modifies cellular spectral amount (4006), smoothing (4007), motion depth (4001), Growth (2005), and controls Brilliance (2000) on nonreference programs. Preset role and original synthesis engine continue to constrain transformations.

## Acoustic and physical modeling: orchestral preferred

Physical/Modal engine (method=5) voices are guided by role-dependent original physical-model character targets. Prefer:

| Role | Orchestral modeling concept |
|---|---|
| Bass | Contrabass, low bowed strings |
| Lead | Solo viola, English horn |
| Pad | Chamber string ensemble, sul tasto bowing |
| Pluck | Orchestral harp, pizzicato strings |
| Keys | Celesta, harp harmonics |
| Percussion | Soft timpani, orchestral mallets |
| Drone | Sustained cello/contrabass textures |
| Texture | String harmonics, bowed partial clouds |

These are synthesized approximations using CP67's original substitute banks and existing physical model, **not recorded symphonic samples** and not claims of realistic instrument reconstruction.

## Pluck bounce: native DSP, not a sequencer

CP69 introduces three host controls **appended after the 231 CP67 descriptors** to maintain historical automation order:

- **5013 Bounce Amount** — 0–100%, default bypass (0).
- **5014 Bounce Rate** — 2–12 Hz, determines the elastic underdamped ripple around a real note attack.
- **5015 Bounce Damping** — 0–100%, controls the decay of that transient motion.

The per-voice damping coefficient is computed per audio block; the note-level oscillator is phase-reset on Note On. There are no artificial note-on retriggers, pitch changes or forced arpeggiation. **All 25 pluck programs** receive native bounce values, while nonpluck programs default to bypass.

## Chorus → stereo delay

Old host IDs intentionally receive new meanings:

| ID | CP68 | CP69 |
|---|---|---|
| 5002 | Chorus Mix | Stereo Delay Mix |
| 5003 | Chorus Enabled | Stereo Delay Enabled |
| 5008 | Chorus Rate (Hz), range 0.02–6 | Delay Time **(seconds)**, same numeric range |
| 5009 | Chorus Spread (%) | Delay Feedback (%), bounded to 82% in DSP |

The actual effect is a **warm stereo fractional-tap feedback delay** (slight channel time offset, channel-local low-pass recirculation, limited cross-channel feedback, bounded signal). Delay time automation crossfades between taps rather than jumping abruptly. Large buffers are allocated in `prepare()`; bypass/reset uses **constant-time logical invalidation** instead of blocking real-time audio with multi-megabyte memory wipes.

**Explicit compatibility caveat:** host automation curves and saved sessions for IDs 5008/5009 retain numeric values but now affect delay rather than chorus. There is no silent identical-state guarantee; this semantic migration is the user's requested replacement.

## GUI and checkpoint protocol

The canonical CP67 WebView2/JUCE registry renames the four effect parameters and appends the three bounce IDs; the interactive inline Bounce trio is placed after the Envelope/Body knobs. Host gestures use native `albedoMessage` begin/param/end; host feedback uses `albedoUpdate`; no document refresh on knob movement. The font, responsive horizontal layout and alchemical identity are preserved.

Implementation: `patches/cp69/apply_cp69.py`, `sync_cp69_gui.py`, `cp69_bounce_controls.js`, `patch_legacy_tests.py`, `package_release.py`. Rebuild in `.github/workflows/albedo-cp69-tonal-orchestra-windows.yml`. Previous RGNES standards remain active.

## Executed local QA

- Native C++20 DSP compilation successful after CP69 patch.
- **234 parameter descriptors** checked with complete generated headers for 192 slots and **25 plucks with nonzero bounce**.
- 264 MIDI lifecycle cases previously passed at 44.1/48/88.2/96 kHz on CP69 base delay revision.
- Dedicated audio-difference tests passed at all four sample rates, demonstrating effect-enabled bounce and delay differences with finite audio and no stuck voice states in the tested cases.
- **Windows CI compilation and Bitwig/ASIO4ALL live audition:** recorded separately; source tests alone do not certify the plugin.

Keep CP68 compiled baseline and user-confirmed CP64R1 stable rollback. No new Baroque influences.
