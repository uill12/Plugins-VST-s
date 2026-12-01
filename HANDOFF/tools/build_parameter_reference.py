#!/usr/bin/env python3
"""Export canonical HTML CP66 parameter registry for the handoff.

This documents the HTML controls and an explicitly-known native gain.
It does NOT assert full runtime parameter parity; inspect the final DSP.
"""
from __future__ import annotations
import argparse
import csv
import json
from collections import Counter
from pathlib import Path

def load(html_file: Path):
    source = html_file.read_text(encoding="utf-8")
    marker = "const cp04Registry="
    pos = source.find(marker)
    if pos < 0:
        raise RuntimeError("Canonical Albedo HTML cp04Registry not found")
    data = json.JSONDecoder().raw_decode(source[pos+len(marker):])[0]
    entries = data["parameters"]
    ids = [int(p["id"]) for p in entries]
    if len(ids) < 190 or len(set(ids)) != len(ids):
        raise RuntimeError(f"Unexpected GUI registry: {len(ids)} entries or duplicate IDs")
    by_id = {int(p["id"]): p for p in entries}
    for key in (1010,1042,1074,1106):
        assert by_id[key]["name"] == "Material" and by_id[key]["max"] == 55
    for key in (6020,6021,6023,6024,6029,6030,6031,6032):
        assert key in by_id, ("Expected arp control absent",key)
    entries = list(entries)+[{
        "id":9003,"name":"CP37 Gain","group":"CP37 Host / Native Addendum",
        "unit":"dB","min":-18,"max":12,"default":0,"stepped":False
    }]
    return entries

def emit(entries,output:Path):
    output.mkdir(parents=True,exist_ok=True)
    columns=("id","name","group","unit","min","max","default","stepped")
    with (output/"PARAMETER_REFERENCE.csv").open("w",newline="",encoding="utf-8") as f:
        w=csv.DictWriter(f,fieldnames=columns)
        w.writeheader()
        for p in entries:
            w.writerow({k:p.get(k,"") for k in columns})
    groups=Counter(str(p.get("group","")) for p in entries)
    lines=[
        "# Albedo CP66 — GUI parameter reference",
        "",
        "Generated from source SHA ec9141397bb64282e65fee1cb575cbfd10e38f38.",
        "",
        f"**Entries:** {len(entries)} (HTML registry + CP37 gain addendum).",
        "",
        "**Scope:** HTML registry plus known supplemental ID 9003. Native registration",
        "may include additional controls. Compare actual reconstructed vitriol_params.hpp",
        "and AlbedoProcessor for complete host automation parity.",
        "",
        "No instrument-quality claim follows from this parameter listing.",
        "",
        "## Groups","",
    ]
    lines += [f"- {k or '(unlabeled)'}: {n}" for k,n in sorted(groups.items())]
    lines += [
        "","## All documented controls","",
        "| ID | Parameter | Group | Min | Max | Default | Unit | Stepped |",
        "|---:|---|---|---:|---:|---:|---|:---:|"
    ]
    for p in entries:
        def fmt(x):return str(x).replace("|","/").replace("\n"," ")
        lines.append("| "+" | ".join([
            fmt(p.get("id","")),fmt(p.get("name","")),fmt(p.get("group","")),
            fmt(p.get("min","")),fmt(p.get("max","")),fmt(p.get("default","")),
            fmt(p.get("unit","")),"Yes" if p.get("stepped") else "No"
        ])+" |")
    lines += [
        "","## Usage","",
        "1. Choose generator method (0–9, no FM), then method-appropriate Character and Material 0–55.",
        "2. Disable unused generators with both Enabled=0 and Level=0.",
        "3. Shape filter, ADSR, Motion/Cellular and effects by instrument role; do not require 4 engines.",
        "4. Arp enable 6020 remains OFF unless intentionally selected; 6030 is host sync and 6032 signature.",
        "5. Legacy character 6024 (0–3) is distinct from 6031 Wolfram character (0–8).",
        "6. ID 6022 is compatibility-only after the no-velocity-accent CP62 revision.",
        "7. Do not introduce new runtime parameter IDs only through metadata.",
        ""
    ]
    (output/"PARAMETER_REFERENCE.md").write_text("\n".join(lines),encoding="utf-8")
    (output/"GUI_PARAMETER_SCHEMA.json").write_text(json.dumps({
        "scope":"canonical HTML plus CP37 gain; not full native runtime enumeration",
        "source_sha":"ec9141397bb64282e65fee1cb575cbfd10e38f38",
        "count":len(entries),"parameters":entries
    },indent=2,ensure_ascii=False)+"\n",encoding="utf-8")

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--html",type=Path,required=True)
    ap.add_argument("--out",type=Path,required=True)
    args=ap.parse_args()
    data=load(args.html)
    emit(data,args.out)
    print(f"Albedo GUI parameter handoff: {len(data)} controls")
if __name__=="__main__":
    main()
