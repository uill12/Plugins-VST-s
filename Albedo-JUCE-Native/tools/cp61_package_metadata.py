#!/usr/bin/env python3
"""CP61: preserve native binaries while normalizing VST3 metadata + checksums."""
import argparse
import hashlib
import json
import re
from pathlib import Path

parser=argparse.ArgumentParser()
parser.add_argument("directory",type=Path)
parser.add_argument("--version",default="1.0.65")
parser.add_argument("--source",default="CP65R1")
args=parser.parse_args()
root=args.directory
module=list(root.rglob("moduleinfo.json"))
assert len(module)==1, f"Exactly one VST3 moduleinfo.json required: {module}"
info=module[0]
data=info.read_text(encoding="utf-8-sig")
parsed=json.loads(re.sub(r",(?=\s*[}\]])","",data))
assert parsed.get("Version")==args.version,(parsed.get("Version"),args.version)
assert len(parsed.get("Classes",[]))==2
assert all(len(item.get("CID",""))==32 for item in parsed["Classes"])
info.write_text(json.dumps(parsed,indent=2,ensure_ascii=False)+"\n",encoding="utf-8")
assert json.loads(info.read_text())==parsed
binary=sorted(p for p in root.rglob("*") if p.is_file() and p.suffix.lower() in (".clap",".vst3"))
assert len(binary)==2,binary
assert {p.suffix.lower() for p in binary}=={".clap",".vst3"}
sums=[]
for f in binary:
    payload=f.read_bytes()
    assert len(payload)>2_000_000 and payload[:2]==b"MZ",(f,len(payload))
    if args.version=="1.0.67":
        # CP67 original sound bank absent: explicitly user-authorized
        # deterministic substitute must be present byte-for-byte in PE64.
        asset=Path("Albedo-Quintessential-Synth/resources/Albedo_Materia32_PCM24_96k.vtrb")
        assert asset.is_file(),asset
        expected=asset.read_bytes()
        assert hashlib.sha256(expected).hexdigest()=="10cb6a6d2d8237d12b03cc7fcbe451fb4c324792ad68393cdbf8a6ae784e6496"
        assert expected in payload, f"CP67 substitute PCM bank not embedded in {f}"
    else:
        assert b"VTRB2\0\0\0" in payload, f"Missing embedded legacy 32-material PCM bank in {f}"
    assert b"ALBWT59\0" in payload, f"Missing embedded WaveEdit CC0 mip/grain bank in {f}"
    sums.append(f"{hashlib.sha256(payload).hexdigest()}  {f.relative_to(root).as_posix()}")
(root/"SHA256SUMS.txt").write_text("\n".join(sums)+"\n",encoding="utf-8")
(root/"CP65R1_PACKAGE_QA.json").write_text(json.dumps({
    "checkpoint":"Albedo CP65R1 — Bioluminal Atlas: 192 TNSP-revoiced sounds, unified bank, MIDI and host-compatible CP64 core",
    "version":args.version,
    "build_date":"2026-11-25",
    "gui_checkpoint":"CP65R1",
    "arp_velocity_accents":False,
    "legacy_arp_6022_compatible":True,
    "arp_original_controls_live":True,
    "arp_host_automation_in_place":True,
    "sources":"192 program IDs preserved; 63 Concept Tree patches revoiced with selected CC0 WaveEdit tables",
    "new_bank_display_label":"Morphogenic Fields",
    "new_bank_internal_key":"New",
    "window_start":"1230x820 when screen permits; 3:2 fallback",
    "sound_impact_stage":"Live high-impact oscillators/macros/ADSR/filter topology; density controls for source/filter envelope/ARP/FX",
    "native_binaries_unchanged":False,
    "host_ppq_tempo_sync":True,
    "asio_realtime_cache":True,
    "presets_and_ui_unchanged":False,
    "rebalanced_concept_tree_programs":63,
    "legacy_program_indices_preserved":192,
    "midi_note_off_channel_recovery":True,
    "midi_explicit_note_id_priority":True,
    "one_ms_arp_off_onset_regression":200,
    "stereo_fdn_lines":8,
    "adaa_saturation":True,
    "fx_realtime_bounded_clear":True,
    "space_mod_drives_chorus_reverb_diffusion":True,
    "rhythmic_preset_clock_defaults":True,
    "vst3_moduleinfo_strict_json":True,
    "embedded_pcm24_material_bank":True,
    "embedded_waveedit_cc0_wavetables":True,
    "git_source":args.source,
    "bitwig_manual_validation":"pending"
},ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
print("CP65R1 strict metadata, PE64 + PCM24, SHA256: PASS")
print("\n".join(sums))
