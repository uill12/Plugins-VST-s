# Rubedo Atlas Drumkit — CP13R3 kit/pad selector and MIDI anti-flicker

**Release candidate:** `0.9.11-cp13r3` · Windows x64 CLAP · 2026-11-29.

**Available:** Installable full-resource CLAP, source, reproducible packaging, QA, and 13-part Google Drive distribution. **Not manually certified within Bitwig Studio**: real host popup, screen redraw and ASIO timing remain for user testing.

## Root cause and correction

The screenshot showed kit `Caustic Lamella`, but the permanently rendered top-right label still said `IONIZED HALOS`. The pad cards still displayed hard-coded `GLASS ...` names, and the dropdown under **SELECTED INSTRUMENT / VOICE 01** opened the **kit** selector instead of changing the instrument under editing. This made selection appear broken even while the underlying 24-kit DSP bank index could change.

**CP13R3:**

- Top **KIT / ATLAS** arrows, name and family pills select the kit (stepped CLAP parameter 0 with plain value `0..23`), changing the **next triggered note's** PCM bank. Notes already sounding finish using the prior kit, by design.
- Lower **SELECTED INSTRUMENT** dropdown shows the real 24 instrument-pad roles and changes only the pad in the editor and Core/Extended page. It does **not** select kits; MIDI-learn target follows editor selection where active.
- All 16 visible pad cards are rebuilt on draw from neutral approved artwork to replace stale `GLASS` text with genuine instrument roles. The artwork's stale top-right kit description is removed and drawn from current kit index / family. No wholesale UI redesign.
- `rb_gui_choose_kit` and `rb_gui_choose_instrument` are cross-platform pure state-transition entry points with unit tests to prevent future miswiring.
- Previously each live MIDI/meter update could call `InvalidateRect(..., NULL, ...)`, prompting a full 1512×1009 `StretchDIBits` directly onto the live HWND. CP13R3 uses **persistent GDI offscreen memory DC + bitmap**, with one final `BitBlt` per dirty region; MIDI note-on/off invalidates only visible affected pad cards, and meter only its status/bar region.
- The 35 ms sequencer timer now invalidates just the step grid and transport, not the full window. The former note-triggered editor selection/page-switching bug remains fixed from CP13R1.
- 16 live knobs, 576 kit/role gain trims, 2304 original PCM24 regions, 24 MIDI pad mappings and save/load `.rbmap`, and CLAP state v3 remain intact. No audio asset rewrites or added DSP latency.

## Regression and build evidence

[GitHub Windows + Linux CI run](https://github.com/uill12/Plugins-VST-s/actions/runs/46297256763): 2/2 jobs **success**. The Linux test tests the kit/pad transition functions, event scheduling and CLAP state. Windows runner compiled the exact core whose bytes were used in the full-resource distribution and ran `LoadLibraryW` / `GetProcAddress(clap_entry)` / `FreeLibrary` successfully. All new GDI imports resolved; no old `MessageBoxA` error 127 regression.

Additional local tests with the **actual original PCM bank**:
- 24/24 kits produce nonzero, mutually distinct audio responses using the same MIDI note.
- Core/Extended pad selector changes editing target without changing active DSP kit; state/automation feedback persists and tests pass.
- 24 kits × 9 instrument roles, six-layer mixes, no clipping, former role-aware gain balance retained.
- Audio starts at frame-exact MIDI event offsets for 44.1 / 48 / 88.2 / 96 kHz.
- Native 7-Zip archive was independently extracted and full CLAP SHA256 exactly matched the packaged binary.

### SHA-256

| File | Size (bytes) | SHA256 |
|---|---:|---|
| Windows CI-tested core | 240640 | `b8fb19885316427668e34e01dfeee54f51460fb2e07eec3752dc01dada263c2e` |
| Full `Rubedo_Atlas_Drumkit.clap` | 378531612 | `c28acd2600862f4fa94c941a1dbeb4cbc603061f90f1430a017cde94fe7b1009` |
| 7z distribution | 378532905 | `842d46a8604088fe092fbe7031276d36801cc57a3ab15c281e0b56df91b1885b` |
| GUI skin (live, stale headings removed) | 4576824 | `b6d7749f24b4ff70f5615a9c15b26b9889cc2bf582a464a76f4ff7dfcdc2c303` |
| Original PCM bank unchanged | 373714116 | `968aa26a3fe0b7abf89e68ff6354977c2e24d30b270e0036219e2906dc856454` |

## Install and rollback

1. Stop Bitwig completely. Back up `C:\Program Files\Common Files\CLAP\Rubedo_Atlas_Drumkit.clap` before replacing.
2. Use full binary directly or download all 13 matching `.7z.001`–`.013` volumes, open **only `.001`** in 7-Zip and extract the `.clap`.
3. Replace the file under the CLAP directory, reopen Bitwig and rescan.
4. Compare **top kit selector** by triggering the same MIDI note after every change. Verify **bottom instrument selector** moves selection between pads 1–24 without changing the kit.
5. Play a rhythm across multiple MIDI pads: the individual pad outlines and meter should update without a whole-window white/tan flash. Test knobs, MIDI Learn, Save/Load Maps, project save/reload and 88.2 kHz.

**Rollback**: [CP13R2 previous working candidate](https://drive.google.com/drive/folders/1UXMzU4HQmORz1zN7qogSVw9he4Rz7kOO). This is a new checkpoint; old binary is not overwritten in Drive or GitHub.

**Limitation:** CI and offline sample tests verify compilation, imports, state and render behavior. They cannot directly certify actual Bitwig GUI interaction or the absence of all flashes on the user's GPU/system. Also, Bitwig's **native preset browser** is a different CLAP extension; this update fixes the plugin's internal kit/instrument selectors, not the host preset browser.
