#!/usr/bin/env python3
"""CP67 experimental release metadata. Never overwrite CP66/CP64 stable binaries."""
import argparse,json,pathlib
p=argparse.ArgumentParser()
p.add_argument("directory",type=pathlib.Path)
args=p.parse_args();root=args.directory
legacy=root/"CP65R1_PACKAGE_QA.json"
assert legacy.is_file(), "Strict Windows PE64/CLAP/VST3 metadata gate not completed"
data=json.loads(legacy.read_text(encoding="utf-8"))
assert data["version"]=="1.0.67",data.get("version")
data.update({
 "checkpoint":"Albedo CP67 Experimental — user Figma/export-derived DSP and 192 programs",
 "build_variant":"JUCE 8 WebView2 native synth with user-authorized substitute materials",
 "source_content":"Original CP67 DSP, 231 parameter definitions, 192 presets and exact compiled native headers verified via payload SHA256",
 "audio_substitution":"CP67 original PCM/wavetable binaries missing in uploaded archive; original deterministic source generator created compatible replacements",
 "old_cp67_resource_sha_matched":False,
 "binary_status":"compiled native plugin and export checks only; manual Bitwig/ASIO4ALL verification pending",
 "full_audition_verification":"CP67 original MP3 audition references do not prove substituted bank audio",
 "release_status":"EXPERIMENTAL CP67 — retain CP66 compiled and CP64R1 user-confirmed rollback",
 "verified_rollback":"CP66 1.0.66 Windows CI; CP64R1 user-confirmed stable"
})
out=root/"CP67_EXPERIMENTAL_PACKAGE_QA.json"
out.write_text(json.dumps(data,indent=2,ensure_ascii=False)+"\n",encoding="utf-8")
legacy.unlink()
print("CP67 experimental package provenance recorded")
