#!/usr/bin/env python3
"""Apply measured CP68 warmer iridescent material permutations to CP67 native build.

Run directly after CP67 imported 192 source presets and BEFORE CMake reconfigure.
No DSP, engine method, plugin ID, source bank, ARP or host automation changes.
"""
from __future__ import annotations
import argparse,hashlib,json,math,pathlib,re,subprocess,sys
ROOTS=('Iridescent Systems','Cellular','Subterranean Matter')
BANKS=('material_factory','recursive_forms','morph_expansion')
def sha_overrides(v):
    return hashlib.sha256(json.dumps(v,sort_keys=True,separators=(',',':'),ensure_ascii=False).encode()).hexdigest()
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--repo',type=pathlib.Path,default=pathlib.Path('.'))
    ap.add_argument('--patch',type=pathlib.Path,default=pathlib.Path('patches/cp68/cp68_warm_branch_patch.json'))
    ap.add_argument('--report',type=pathlib.Path,default=pathlib.Path('CP68_Integration_QA.json'))
    a=ap.parse_args();repo=a.repo.resolve();patch=(repo/a.patch).resolve();data=json.loads(patch.read_text(encoding='utf-8'))
    assert data['schema']=='albedo-cp68-warm-branches/v1'
    expected=data['presets'];assert len(expected)==152
    metadata=repo/'Albedo-JUCE-Native/Metadata'
    paths=[metadata/(b+'_bank.json') for b in BANKS]
    banks=[json.loads(p.read_text(encoding='utf-8')) for p in paths]
    rows=sum(banks,[])
    assert len(rows)==192 and [r['index'] for r in rows]==list(range(192))
    refs={r['index'] for r in rows if r['family'] in ROOTS}
    assert len(refs)==40
    original_ref={r['index']:json.dumps(r,sort_keys=True) for r in rows if r['index'] in refs}
    schema=json.loads((metadata/'cp67_parameter_registry.json').read_text(encoding='utf-8'))
    defs={str(d['id']):d for d in schema};assert len(defs)==231
    checkpoint_ids=('1000','1032','1064','1096','6020','6021','6024','6027','6029','6030','6031','6032','3110','3111','3131')
    changed=[]
    for item in expected:
        i=int(item['index']);assert i not in refs
        row=rows[i]
        assert (row['name'],row['family'],row['role'])==(item['name'],item['family'],item['role'])
        if sha_overrides(row['overrides'])!=item['original_parameters_sha256']:
            raise RuntimeError(f'Wrong CP67 source or already-transformed bank at preset {i}. Abort to preserve reproducibility')
        v=row['overrides']
        assert all(k in v and k in defs and k not in checkpoint_ids for k in item['changes'])
        for key,value in item['changes'].items():
            d=defs[key]
            assert isinstance(value,(int,float)) and math.isfinite(value)
            assert float(d['min'])<=float(value)<=float(d['max']),(i,key,value)
            if d['stepped'] and value!=round(value):raise RuntimeError(f'Stepped native param mismatch {i} {key}')
            v[key]=value
        changed.append(i)
    assert len(changed)==152 and len(set(changed))==152
    assert all(json.dumps(rows[i],sort_keys=True)==original_ref[i] for i in refs)
    assert len({r['name'] for r in rows})==192
    for p,b in zip(paths,(rows[:64],rows[64:128],rows[128:])):
        p.write_text(json.dumps(b,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    # Compile-time source of truth: regenerate the native constexpr headers too.
    subprocess.run([sys.executable,str(repo/'patches/cp68/emit_cp68_headers.py'),'--root',str(repo)],check=True)
    project=repo/'Albedo-JUCE-Native/CMakeLists.txt'
    old=project.read_text(encoding='utf-8')
    new,n=re.subn(r'(project\(AlbedoJUCE VERSION )1\.0\.67( LANGUAGES)',r'\g<1>1.0.68\g<2>',old,count=1)
    if n!=1:raise RuntimeError('CP67 native CMake version 1.0.67 missing; refuse plugin identity mutation')
    project.write_text(new,encoding='utf-8')
    # No wavetable/PCM replacements in CP68: use verified CP67 user-authorized banks unchanged.
    for name in ('Albedo_Materia32_PCM24_96k.vtrb','Albedo_CP59_WaveEdit_MorphGrain.albw'):
        p=repo/'Albedo-Quintessential-Synth/resources'/name
        assert p.is_file() and p.stat().st_size>1_000_000
    report={'checkpoint':'CP68 warm-leaning iridescent regeneration','version':'1.0.68',
     'root_families_preserved':list(ROOTS),'presets_untouched':40,'presets_regenerated':152,
     'native_parameter_ids_added':0,'plugin_identifiers_unchanged':True,
     'synthesis_methods_and_arpeggiator_unchanged':True,
     'validated_before_native_build':True,
     'rendered_audio_qa':'CP68_WARM_IRIDESCENT_QA.json and CP68_WARM_OUTLIER_QA.json from original 48k offline DSP',
     'bitwig_tested':False,'windows_native_binary_built':False,'updated_slots':changed}
    out=(repo/a.report).resolve();out.parent.mkdir(parents=True,exist_ok=True)
    out.write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    print('CP68: 152 warm sound vectors applied, 40 reference slots byte-equivalent, 231 registered IDs valid, 192 C++ slots regenerated')
if __name__=='__main__':main()
