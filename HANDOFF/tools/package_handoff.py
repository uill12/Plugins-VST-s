#!/usr/bin/env python3
"""Validate and checksum a complete Albedo CP66 handoff staging directory.

No network and no synthesis/build occurs here. This is a packaging gate.
Reject incomplete or incorrectly paired source/binary metadata, rather than
publishing a deceptive "complete" handoff ZIP.
"""
from __future__ import annotations
import argparse
import hashlib
import json
from datetime import datetime,timezone
from pathlib import Path

SOURCE_SHA="ec9141397bb64282e65fee1cb575cbfd10e38f38"
BANK_NAMES=("material_factory_bank.json","recursive_forms_bank.json","morph_expansion_bank.json")

def digest(p:Path):
    h=hashlib.sha256()
    with p.open("rb") as f:
        for b in iter(lambda:f.read(2**20),b""):
            h.update(b)
    return h.hexdigest()

def find_one(root:Path,name:str):
    matches=list(root.rglob(name))
    matches=[p for p in matches if p.is_file()]
    if len(matches)!=1:
        raise RuntimeError(f"Expected exactly one {name} in {root}, got {len(matches)}")
    return matches[0]

def verify_binaries(root:Path):
    if not root.is_dir():
        raise RuntimeError("Compiled Windows CLAP/VST3 artifact was not downloaded")
    clap=[p for p in root.rglob("*.clap") if p.is_file()]
    vst=[p for p in root.rglob("*.vst3") if p.is_file()]
    assert len(clap)==1 and len(vst)==1,(clap,vst)
    assert clap[0].stat().st_size>2_000_000
    assert vst[0].stat().st_size>2_000_000
    hashes=find_one(root,"SHA256SUMS.txt")
    verified=0
    for line in hashes.read_text(encoding="utf-8-sig").splitlines():
        if not line.strip():continue
        pieces=line.split(None,1)
        if len(pieces)!=2:
            raise RuntimeError("Invalid native package SHA256SUMS line")
        expected,path=pieces
        found=root/path.strip()
        if not found.is_file() or digest(found).lower()!=expected.lower():
            raise RuntimeError(f"Native plugin checksum mismatch: {path}")
        verified+=1
    if verified!=2:
        raise RuntimeError(f"Expected two native binary hashes, found {verified}")
    provenance=find_one(root,"CP66_EXPERIMENTAL_BUILD_PROVENANCE.txt")
    p=provenance.read_text(encoding="utf-8-sig")
    if SOURCE_SHA not in p or "1.0.66" not in p:
        raise RuntimeError("Native binary artifact is from wrong source/version")
    qa=find_one(root,"CP66_EXPERIMENTAL_PACKAGE_QA.json")
    data=json.loads(qa.read_text(encoding="utf-8-sig"))
    if data.get("version")!="1.0.66" or data.get("release_status","").find("EXPERIMENTAL")<0:
        raise RuntimeError("Native package falsely represents version/release status")
    return {"clap_bytes":clap[0].stat().st_size,
            "vst3_binary_bytes":vst[0].stat().st_size,
            "clap_path":clap[0].relative_to(root).as_posix(),
            "vst3_path":vst[0].relative_to(root).as_posix(),
            "verified_native_sha256_entries":verified}

def verify_preset_banks(root:Path):
    banks=[]
    for name in BANK_NAMES:
        p=find_one(root,name)
        banks.append(json.loads(p.read_text(encoding="utf-8")))
    all_p=sum(banks,[])
    if len(all_p)!=192 or [p["index"] for p in all_p]!=list(range(192)):
        raise RuntimeError("Final CP66 preset bank is not the exact 192 index sequence")
    if not all(p.get("instrument_quality_search",{}).get("requires_rendered_qa",False)
               and p.get("root_material") and p.get("concept_tree_terminal") for p in all_p):
        raise RuntimeError("Final bank lacks CP66 sound provenance metadata")
    try:
        normalization=json.loads(find_one(root,"CP66_Registered_Range_Normalization_QA.json").read_text())
        corrections=normalization.get("corrected_values")
        if corrections!=181:
            raise RuntimeError(f"Unexpected CP66 normalized range corrections: {corrections}")
    except FileNotFoundError:
        raise RuntimeError("CP66 normalization proof missing")
    return {"programs":192,"root_classes":len({p["root_material"]["type"] for p in all_p}),
            "unique_preset_names":len({p["name"] for p in all_p}),
            "source_sha_count":len({p["root_material"]["licensed_source_sha256"] for p in all_p})}

def verify(root:Path):
    lock=json.loads(find_one(root/"HANDOFF","SOURCE_LOCK.json").read_text(encoding="utf-8"))
    if lock.get("exact_compiled_source_sha")!=SOURCE_SHA:
        raise RuntimeError("Handoff lock does not match tested Windows source")
    source=root/"SOURCE/REPOSITORY_AT_COMPILED_SHA"
    necessary=(
        source/"build-sources/Albedo_CP13_CI_Source_NoBank.zip",
        source/"patches/cp66/root_materials.py",
        source/"patches/cp66/quality_candidates.py",
        source/"patches/cp66/normalize_registered_ranges.py",
        source/"patches/cp66/audit_integrity.py",
        source/"patches/cp59/concept_tree_selection.json",
        source/"patches/cp65/retimbre_bioluminal.py",
        source/".github/workflows/albedo-cp51-morph-tree-windows.yml",
        source/"Albedo-JUCE-Native/CMakeLists.txt",
        source/"ui/Albedo_CP30_CP22_Landscape_3x2.html",
        root/"HANDOFF/00_START_HERE.md",
        root/"HANDOFF/01_REQUIREMENTS_AND_METHODS.md",
        root/"HANDOFF/02_ARCHITECTURE_PARAMETERS_GUI.md",
        root/"HANDOFF/03_REPRODUCIBLE_BUILD.md",
        root/"HANDOFF/04_QA_RELEASE_ROLLBACK.md",
        root/"HANDOFF/05_FILES_AND_EXTERNALS.md",
        root/"HANDOFF/CONTINUE_IN_NEW_CHAT.md",
        root/"PARAMETER_REFERENCE.csv",
        root/"PARAMETER_REFERENCE.md",
    )
    missing=[str(p.relative_to(root)) for p in necessary if not p.is_file()]
    if missing:
        raise RuntimeError("Missing required handoff files: "+", ".join(missing))
    cmake=(source/"Albedo-JUCE-Native/CMakeLists.txt").read_text(encoding="utf-8")
    assert "project(AlbedoJUCE VERSION 1.0.66" in cmake
    assert "NEEDS_WEBVIEW2 TRUE" in cmake
    orig=root/"EXTERNAL/CP51_VERIFIED_INPUT"
    for name in BANK_NAMES:
        find_one(orig,name)
    binary_summary=verify_binaries(root/"EXTERNAL/CP66_WINDOWS_BINARIES")
    preset_summary=verify_preset_banks(root/"EXTERNAL/CP66_FINAL_PRESETS")
    reconstructed=root/"EXTERNAL/CP66_RECONSTRUCTED_DSP"
    if not reconstructed.is_dir() or not any(reconstructed.rglob("*.cpp")):
        raise RuntimeError("Reconstructed native DSP source artifact not present")
    qa=root/"EXTERNAL/CP66_GENERATION_QA"
    if not qa.is_dir() or not list(qa.rglob("CP66_Real_Parameter_Audit_QA.json")):
        raise RuntimeError("Standalone CP66 generation audit missing")
    return lock,binary_summary,preset_summary

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("root",type=Path)
    args=ap.parse_args()
    root=args.root.resolve()
    lock,bin_data,preset_data=verify(root)
    # Exclude this manifest and the sum list from their own hashes.
    paths=sorted((p for p in root.rglob("*")
                  if p.is_file() and p.name not in ("MANIFEST.json","SHA256SUMS.txt")),
                 key=lambda p:p.relative_to(root).as_posix())
    records=[]
    for p in paths:
        records.append({"path":p.relative_to(root).as_posix(),
                        "bytes":p.stat().st_size,"sha256":digest(p)})
    (root/"SHA256SUMS.txt").write_text("".join(
        f'{r["sha256"]}  {r["path"]}\n' for r in records),encoding="utf-8")
    manifest={
        "schema":"albedo-full-handoff/v1",
        "generated_at_utc":datetime.now(timezone.utc).isoformat(),
        "exact_compiled_source_sha":SOURCE_SHA,
        "verified_windows_run_id":46156443507,
        "windows_run_status":"completed success (verified before packaging)",
        "release_status":"CP66 1.0.66 Experimental; CP64R1 is user-approved stable rollback",
        "binary_verification":bin_data,
        "final_preset_verification":preset_data,
        "completeness":"required code, CP51 input, final CP66 banks, reconstructed DSP, native binaries and docs present",
        "packaged_file_count":len(records),
        "records":records
    }
    (root/"MANIFEST.json").write_text(json.dumps(
        manifest,indent=2,ensure_ascii=False)+"\n",encoding="utf-8")
    print(f"Complete Albedo CP66 handoff PASS: {len(records)} files; 192 final presets; two verified native binaries.")
if __name__=="__main__":
    main()
