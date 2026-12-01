# 02 — DSP, PARAMETER REGISTRY, MIDI, PRESETS, WEBVIEW2 GUI

## Architecture and runtime source of truth

```text
DAW (Bitwig) / CLAP or VST3
       |
       v
JUCE 8 processor & host-state bridge [AlbedoProcessor.cpp / AlbedoProcessor.h]
       | MIDI note ownership, sustain/CCs, transport, PPQ/tempo, program state
       v
Albedo native DSP (reconstructed `Albedo-Quintessential-Synth/src/vitriol_dsp.cpp`)
       | 4 synthesis engines + coupling/morph + filter + envelopes
       | cellular/modulation + 8-line FDN/ADAA/chorus/diffusion + output guard
       v
Stereo audio output (host-compatible reported latency)
       ^
       |
WebView2 source of truth: canonical 3:2 responsive HTML
       <-> native JS event bridge (no page rebuild on param update)
       + JUCE native editor fallback
```

The live plugin is the **JUCE 8 WebView2 HTML variant**. `Albedo-JUCE-Native/Metadata/PLUGIN_IDENTITY.json` carries an older CP34 record; the current build version is from `Albedo-JUCE-Native/CMakeLists.txt` 1.0.66 and compiled artifact provenance. Do NOT confuse with the separate `albedo-juce-native-no-webview2` project.

### Critical code locations

- Audio engine base: `build-sources/Albedo_CP13_CI_Source_NoBank.zip` plus historical authenticated DSP patches and Windows reconstruction steps (not all unpacked into branch file tree).
- DSP implementation after reconstruction: `Albedo-Quintessential-Synth/src/vitriol_dsp.cpp`, `include/vitriol_dsp.hpp`, `include/vitriol_params.hpp`, `include/AlbedoCellArp.inc`.
- JUCE processor: `Albedo-JUCE-Native/Source/AlbedoProcessor.cpp/.h`.
- JUCE WebView editor: `Albedo-JUCE-Native/Source/AlbedoWebViewEditor.cpp/.h`.
- Native editor fallback: `Albedo-JUCE-Native/Source/AlbedoEditor.cpp/.h`.
- MIDI idle guard: `Albedo-JUCE-Native/Source/AlbedoMidiIdleGuard.hpp`.
- Output guard/latency: `Albedo-JUCE-Native/Source/AlbedoOutputGuard.hpp`.
- GUI/parameter schema: `ui/Albedo_CP30_CP22_Landscape_3x2.html` (canonical source); `Albedo-JUCE-Native/Assets/juce_cp33_bridge.js` and CP35/CP38/CP52/CP54/CP56/CP57/CP59 JS modules.
- Native program headers: `Albedo-JUCE-Native/Source/AlbedoPrograms.hpp` plus generated `AlbedoMaterialBank.hpp`, `AlbedoCreativeBank.hpp`, `AlbedoMorphBank.hpp`.
- Taxonomy/roles: `Albedo-JUCE-Native/Metadata/factory_preset_taxonomy.json`, `Source/AlbedoPresetTaxonomy.hpp`.
- Preset vectors **at build time**: `Albedo-JUCE-Native/Metadata/material_factory_bank.json`, `recursive_forms_bank.json`, `morph_expansion_bank.json`. The *tracked* versions may be CP51 baseline; the **CP66 final JSON in the CI artifact** is authoritative for the compiled presets.
- GUI/RGNES original principles: `standards/GUI_REFERENCE_TO_NATIVE_SOP_v1.0.md`, `standards/RGNES_JUCE8_STANDARD_CP36.md`, `standards/RELEASE_GATE_CHECKLIST.md`.

## Four engine sound design

The four visually represented generators are **Ignis / Aer / Aqua / Terra** (A/B/C/D). The engines can have one of the ten implemented methods:

| Index | Method | Intended tone design |
|---|---|---|
| 0 | Analog / Subtractive | simple/round to broad harmonic cores |
| 1 | Wavetable / Vector | periodic source profiles, morph/editable selected material |
| 2 | Harmonic / Additive | partial placement / selective harmonic emphasis |
| 3 | Granular / Cloud | temporal granules, evolving sources |
| 4 | Spectral / Resynthesis | engineered spectral material and contour |
| 5 | Physical / Modal | pitched physical resonances and struck/plucked decay |
| 6 | Noise / Stochastic | controlled unpitched excitation, breath/friction/texture |
| 7 | Sample / Time Warp | temporal sample material manipulation |
| 8 | Phase Distortion | geometric harmonic shaping and digital body |
| 9 | Generative / Cellular | deterministic/stochastic-inspired patterns with pitch guard |

These are **DSP method selectors**, not “instruments” that all have to be used by every patch. FM synthesis was explicitly excluded. Each engine exposes enabled, level, material selector, character controls, note behavior and other method-appropriate functions, with the actual native DSP providing the final semantic meaning.

## Live parameter key

The authoritative integer ID namespace is read from the native processor registration and its host bridge, not from handoff prose. The package's generated `PARAMETER_REFERENCE.csv` and `PARAMETER_REFERENCE.md` enumerate the **canonical HTML registry**, which must be reconciled against any native-only additions. Historically CP64R1 reportedly had 227 registered parameters; do not use that count as a CP66 completeness assertion without parsing the final plugin.

| IDs | Meaning / caveat |
|---|---|
| 1000/1032/1064/1096 | Generator method A/B/C/D; enum 0..9 |
| 1001/1033/1065/1097 | Generator enabled 0/1; must agree with audible level |
| 1002/1034/1066/1098 | Generator nominal levels 0..100; **not** measured RMS contribution |
| 1006..1009 (+32 per generator) | Four character/timbre controls; range 0..100; method-dependent sound meaning |
| 1010/1042/1074/1106 | Material ID; original PCM 0–31, CC0 WaveEdit 32–55. GUI now maps 0–55 |
| 1014 (+32 per generator) | Transient shape |
| 2200..2205 | Reciprocal source-coupling controls; any “audio contribution” graph requires actual DSP measurement |
| 3000/3001 and nearby | Corpus filter cutoff/resonance, filter topology and routing |
| 3010/3011/3012 | Filter A type, Filter B type and routing; stepped enums |
| 3100..3103 | Main envelope attack/decay/sustain/release (check registered units/ranges) |
| 3110.. | Pitch behavior, voice mode, tuning and other performance controls |
| 4000..4003 | Cellular motion rate/depth and Wolfram rule |
| 4013/4014 | LFO range/cellular-related controls in the GUI registry; not necessarily generic “amount” |
| 5000/5001 | Saturation mix/enable |
| 5002/5003 | Chorus mix/enable |
| 5004/5005 | Reverb mix/enable |
| 5006/5007 | Diffusion mix/enable |
| 6000..6015 | Arpeggiator step gate states |
| 6020 | Arpeggiator enabled: **do not force on during preset generation** |
| 6021 | Host-relative arpeggiator division; at 110 BPM / 1/16 must be properly synced |
| 6022 | Deprecated velocity-accent control: retained in host state for backward compatibility but no audible accents after CP62 |
| 6023 | Arpeggiator gate |
| 6024 | Legacy character enum 0–3; CP66 normalized out-of-range old presets |
| 6027/6028/6029 | Step length (4–16), rotate, internal tempo (40–240 BPM) |
| 6030 | DAW sync toggle |
| 6031 | Wolfram character (0–8); **distinct from legacy 6024** |
| 6032 | Time-signature selector |
| 9000/9001 | Master/guard-related controls; protect as existing host state |
| 9002/9003 | Oversampling/native gain addenda, see CP37 integrated UI code |

The exact full registry is serialized by `HANDOFF/tools/build_parameter_reference.py`; it includes min/max/default/step type for every canonical HTML entry. **A list generated from HTML is not proof that all native parameters appear there.** Compare against the processor's finalized runtime registration before declaring 100% parity.

### Parameter safety rules

1. An existing ID must never change meaning, range semantics, or automation interpretation silently.
2. All JSON overrides must be finite, range-valid and integer-valued for stepped enums; CP66 `normalize_registered_ranges.py` and `audit_integrity.py` enforce this.
3. If inactive engine, write **both** level 0 and enabled 0; disable unintended saturation/FX when clean character is intentional.
4. Never add a new parameter only in preset JSON. Add in DSP registration, GUI mapping, serialization/migration, host automation and QA *together*.
5. Preserve original pitch behavior, note IDs, voices, PPQ/transport and arp-off immediate note response.

## Presets and source material

- **One visible factory collection:** `ALBEDO · BIOLUMINAL ATLAS`, **192 programs**. Historic internal keys `Factory`, `Creative`, `New` stay for host compatibility; they are not separate visible factory banks.
- **Roles:** Bass, Lead, Pad, Pluck, Keys, Percussion, Drone, Texture. Naming is concise, creative, conventional—not `morphogenic field 37`.
- **CP65R1 revoicing:** 192 sound configurations and 64 new program names (indices 128–191). CP66 then generated new divergent possibilities retaining original 192 index identities.
- **CP66 root types:** fundamental, low-harmonic, vocal-formant, acoustic-resonant, metallic-spectral, digital-inharmonic, evolving-granular, stochastic.
- **Complexity:** minimal / restrained / layered / dense (1–4 active engines) may vary within a source type.
- **WaveEdit:** 24 selected source files, exact SHA-256 and CC0 declaration pinned in `patches/cp59/concept_tree_selection.json`; 32 original PCM sources retained.
- **Noise:** method 6 only when legitimately audible and intentional; terminal stage uses C/D as supporting excitation where appropriate.
- **Generated candidate quality:** 8 proposals/patch (1,536 total), selection via source-aware **parameter proxy + structural novelty**. Does not certify instrument sound.
- Source provenance and terminal metadata are development-only; **do not** add them as a synth runtime filter or obscure the visible browser.

## MIDI/arp hard constraints

- CP61 note-off: priority exact CLAP note ID; otherwise oldest note press of matching pitch, channel-aware whenever possible.
- Sustain CC64, CC121/123 and transport reset must not create orphaned held keys; idle/re-entry cannot require restart.
- No forced timeout on a *legitimate* sustained note; test host MIDI event stream and processor ownership separately.
- CP64 first-note idle guard and CP57 PPQ sync remain mandatory.
- Test chords with 12 or more active notes, quick repeated same pitch, wrong-channel note-offs, arp enable/disable transitions, 110 BPM / 1/16 and 44.1/48/88.2/96 kHz.
- Output attack delay: account for the output guard's **63 samples** and DAW/driver buffering before blaming the ADSR or disabled arp.
- CP62 removed arp velocity accents while keeping ID 6022 readable.

## GUI/UX rules

- Preserve original logo/Albedo/Nigredo theme, fonts (do not redistribute font files), glossy soft UI and gold/purple/earth character established in project.
- Horizontal 3:2 responsive window, compact parameter modules, controls sized by sound impact. Prefer knobs over sliders where convenient; host mouse-wheel should be smooth and synchronized.
- Four engine sound blocks, center network/morph XY, filters, envelope, cellular motion, modulation, effects, arpeggiator and preset browser.
- No full DOM/document reload when knobs move or a preset is selected; no preset-browser click resizing the plugin outer window. Update only the relevant controls/graphs.
- Arpeggiator additional steps must be faded/inactive when unavailable by step-length knob.
- Preview/test rendering must exactly reflect the plugin-controlled parameter state; HTML-only changes not equivalent to native integration.
- Browser lists name × family × role and remains inside viewport. Host program selection must be functional after preset changes.
- RGNES standards apply **by default**; preserve Albedo's own established visual identity, unlike Nereida.

