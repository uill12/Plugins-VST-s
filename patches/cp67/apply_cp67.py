#!/usr/bin/env python3
"""Integrate the exact user CP67 export and explicit synthetic substitutions into a
reconstructed CP66 JUCE Windows tree, preserving host/plugin IDs.

Run after CP66's original reconstruction+source QA/header generation and before
FINAL CMake reconfigure/native plugin compilation. Never call CP66's terminal
preset generator on the CP67 metadata after this importer.
"""
from __future__ import annotations
import argparse,hashlib,json,pathlib,re,shutil

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def copy(source,target):
    if not source.is_file():raise RuntimeError('CP67 required file absent: '+str(source))
    target.parent.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(source,target)
    return {'path':str(target),'bytes':target.stat().st_size,'sha256':sha(target)}

def main():
    p=argparse.ArgumentParser();p.add_argument('--repo',type=pathlib.Path,default=pathlib.Path('.'))
    p.add_argument('--imported',type=pathlib.Path,required=True)
    p.add_argument('--report',type=pathlib.Path,required=True)
    args=p.parse_args();repo=args.repo.resolve();src=args.imported.resolve()
    assert (src/'CP67_SOURCE_VERIFIED.json').is_file(),'Run unpack_cp67.py with hash validation first'
    resources=src/'resources'
    manifest=json.loads((resources/'CP67_SUBSTITUTION_MANIFEST.json').read_text(encoding='utf-8'))
    assert manifest['checkpoint']=='CP67 with user-authorized sound substitution'
    files=[]
    for f in ['vitriol_dsp.cpp']:
        files.append(copy(src/'dsp/src'/f,repo/'Albedo-Quintessential-Synth/src'/f))
    for f in ['vitriol_dsp.hpp','vitriol_params.hpp','AlbedoCellArp.inc']:
        files.append(copy(src/'dsp/include'/f,repo/'Albedo-Quintessential-Synth/include'/f))
    for f in ['material_factory_bank.json','recursive_forms_bank.json','morph_expansion_bank.json']:
        files.append(copy(src/'Albedo-JUCE-Native/Metadata'/f,repo/'Albedo-JUCE-Native/Metadata'/f))
    for f in ['AlbedoMaterialBank.hpp','AlbedoCreativeBank.hpp','AlbedoMorphBank.hpp']:
        files.append(copy(src/'Albedo-JUCE-Native/Source'/f,repo/'Albedo-JUCE-Native/Source'/f))
    files.append(copy(src/'dsp/parameters_cp67.json',repo/'Albedo-JUCE-Native/Metadata/cp67_parameter_registry.json'))
    dst_resources=repo/'Albedo-Quintessential-Synth/resources'
    for srcname,dstname in [
       ('cp67_materia_SUBSTITUTE.vtrb','Albedo_Materia32_PCM24_96k.vtrb'),
       ('cp67_waveedit_SUBSTITUTE.albw','Albedo_CP59_WaveEdit_MorphGrain.albw')]:
        files.append(copy(resources/srcname,dst_resources/dstname))
    c=repo/'Albedo-JUCE-Native/CMakeLists.txt';raw=c.read_text(encoding='utf-8')
    after,n=re.subn(r'(project\(AlbedoJUCE VERSION )1\.0\.66( LANGUAGES)',r'\g<1>1.0.67\g<2>',raw,count=1)
    if n!=1:raise RuntimeError('CP66 version anchor absent in CMake; refuse silent mismatch')
    c.write_text(after,encoding='utf-8')
    files.append({'path':str(c),'sha256':sha(c)})
    # Expose the *same* 4 new host parameter IDs through the original HTML
    # registry; no unrelated style/layout or plugin IDs are altered.
    h=repo/'ui/Albedo_CP30_CP22_Landscape_3x2.html';html=h.read_text(encoding='utf-8')
    marker='const cp04Registry=';start=html.find(marker)
    if start<0:raise RuntimeError('Authoritative CP04 HTML registry missing')
    begin=start+len(marker)
    old,offset=json.JSONDecoder().raw_decode(html[begin:])
    srcdefs=json.loads((src/'dsp/parameters_cp67.json').read_text(encoding='utf-8'))
    cpdefs={int(d['id']):d for d in srcdefs}
    extra=[4004,4005,4006,4007];have={int(d['id']) for d in old['parameters']}
    if any(i in have for i in extra):raise RuntimeError('CP67 params already in HTML; avoid double append')
    old['parameters'].extend(cpdefs[i] for i in extra)
    replacement=json.dumps(old,separators=(',',':'),ensure_ascii=False)
    html=html[:begin]+replacement+html[begin+offset:]
    # CSS/JS copy from tested, standalone CP67 rotary module; native backend
    # receives one 'param|id|value' at a time and never recreates the document.
    script=(repo/'patches/cp67/cp67_cellular_controls.js').read_text(encoding='utf-8')
    if '</script>' in script.lower():raise RuntimeError('Unsafe inline JS script delimiter')
    if html.count('</body>')!=1:raise RuntimeError('Cannot locate single HTML body close')
    html=html.replace('</body>','<script>\n'+script+'\n</script>\n</body>')
    h.write_text(html,encoding='utf-8')
    files.append({'path':str(h),'sha256':sha(h)})
    # Safeguard: every supplied CP67 override must exist in the native schema;
    # all 192 slots and 231 registered host IDs remain available.
    rows=[]
    for name in ('material_factory_bank','recursive_forms_bank','morph_expansion_bank'):
        rows.extend(json.loads((repo/'Albedo-JUCE-Native/Metadata'/(name+'.json')).read_text()))
    assert len(rows)==192 and [r['index'] for r in rows]==list(range(192))
    assert len(cpdefs)==231 and len({d['id'] for d in srcdefs})==231
    for row in rows:
        for pid,value in row['overrides'].items():
            d=cpdefs[int(pid)]
            if not (d['min']<=value<=d['max']):raise RuntimeError(f"CP67 program {row['index']} invalid param {pid}")
        for pid in extra:
            assert str(pid) in row['overrides']
    assert all(token in h.read_text(encoding='utf-8') for token in ['4004','4005','4006','4007','cp67-cellular-controls'])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    result={
      'checkpoint':'CP67 Experimental user export + authorized substitute banks',
      'actual_user_export_source_verified':True,'presets':192,'registered_params':231,
      'new_param_ids':extra,'plugin_version':'1.0.67',
      'resources_are_substitutes':True,'substitute_manifest':manifest,
      'compiled_plugin_qa':'pending, do not infer from successful import',
      'changed':files}
    args.report.write_text(json.dumps(result,indent=2)+'\n')
    print('CP67 native source+GUI+all presets integrated; new ID 4004..4007; substitution manifest verified')
if __name__=='__main__':main()
