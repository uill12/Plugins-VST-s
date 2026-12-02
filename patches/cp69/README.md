# Albedo CP69 — Tonal Motion, Orchestral Physical Modeling, Spring Bounce and Delay

CP69 modifies the user-approved CP68 candidate bank **after** CP67 DSP/user-bank import, CP68 warm regeneration and C++ header emission. It keeps existing CLAP/VST3 plugin IDs and all 192 program slots.

- **Tonal reference:** Max Cooper-like creative *method*, treated as high-priority tonal sound sculpting (semi-generative, fine spectral details, moving pads and harmonic bodies) rather than attempting to reproduce any specific artist recording, effects, percussion, or protected sample. Source-specific artist tags from earlier versions are historical provenance, not binding cloning targets.
- **Orchestral physical inspiration:** prefer contrabass/cello, viola/English horn, chamber strings, harp/pizzicato, celesta, soft timpani and string harmonics, synthesized from existing original oscillator/physical model sources (no proprietary orchestral samples).
- **Bounce:** 25 pluck presets receive native 5013 Amount, 5014 Rate and 5015 Damping. This per-voice amplitude articulation resets at every note, is distinct from the arpeggiator, and has amount=0 exact bypass. Timings never alter note pitch.
- **Delay replaces Chorus:** no LFO chorusing remains. Existing automation IDs **5002/5003** now control stereo delay wet/enabled, **5008** time in **seconds** (0.02–6; numeric range unchanged), **5009** feedback (0–100%). This is an explicitly requested semantic migration; saved chorus automation will now operate delay and should be reviewed. Stereo taps use a short crossfade on time automation, bounded feedback, low-pass echoes, and preallocated buffers.
- **Host/UI:** three new IDs appended *after* the 231 historic IDs. The canonical WebView2 registry and live three-knob inline control synchronize via JUCE events and preserve current RGNES rendering (no full DOM reload).
- **Tests:** original native CP67 DSP and 192 bank baseline, 264 native single-note cases across 44.1/48/88.2/96kHz passed locally. Dedicated delay/bounce output-difference tests passed at all four rates, no NaN/stuck samples. The long-running 12-voice stress test and Windows ASIO4ALL still require final verification. All existing Windows CTests remain enabled, and the CP60 private test names are migrated from Chorus to Delay.

Current CP69 is **experimental** until the Windows CI build and Bitwig host checks finish. Keep user-confirmed stable CP64R1, compiled CP67 and compiled CP68 as rollbacks. Baroque influences remain excluded.

## Windows CP69 integration gate

The CP69 Windows workflow, `.github/workflows/albedo-cp69-tonal-orchestra-windows.yml`, preserves every prior 17-step native CTest and adds `cp69_real_stereo_delay_and_pluck_bounce` (C++ output comparison at 44.1/48/88.2/96 kHz). RGNES desktop GUI changes are an additive WebView2 module; no reload-on-knob action.

Historical `5008` and `5009` meanings explicitly change from chorus rate/spread to delay time/feedback. Existing sessions may require rechecking automation for these IDs; synth IDs remain unchanged.
