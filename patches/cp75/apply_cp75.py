#!/usr/bin/env python3
"""Install the exact approved CP75 UI and CP72 sound candidate after CP69 reconstruction."""
import base64,hashlib,io,json,math,pathlib,re,subprocess,sys,zipfile
root=pathlib.Path('.').resolve()
patch=root/'patches/cp75'
raw=base64.b64decode(''.join(p.read_text(encoding='ascii').strip() for p in sorted(patch.glob('payload_*.b64'))),validate=True)
assert hashlib.sha256(raw).hexdigest()=='55f6f755e6aeddf5e8cf94d68cb63126e297462728c5ce602b0b144cc23e018a','CP75 transfer checksum mismatch'
with zipfile.ZipFile(io.BytesIO(raw)) as z:
    manifest=json.loads(z.read('CP75_OVERLAY_MANIFEST.json'))
    assert len(manifest)==10 and set(z.namelist())==set(manifest)|{'CP75_OVERLAY_MANIFEST.json'}
    for path,digest in manifest.items():
        dest=root/path
        assert dest.resolve().is_relative_to(root) and dest.is_file(),path
        data=z.read(path)
        assert hashlib.sha256(data).hexdigest()==digest,path
        dest.write_bytes(data)
cmake=root/'Albedo-JUCE-Native/CMakeLists.txt'
s=cmake.read_text(encoding='utf-8')
old='project(AlbedoJUCE VERSION 1.0.69 LANGUAGES C CXX RC)'
assert s.count(old)==1
cmake.write_text(s.replace(old,old.replace('1.0.69','1.0.75')),encoding='utf-8')
# A CP69 or earlier saved state lacks the new parameter. Default to its
# historical law before replaying saved values; CP75 states override it.
processor=root/'Albedo-JUCE-Native/Source/AlbedoProcessor.cpp'
s=processor.read_text(encoding='utf-8')
anchor='    currentProgram.store (juce::jlimit (0, getNumPrograms()-1, in.readInt()));'
assert s.count(anchor)==1
processor.write_text(s.replace(anchor,'    if(auto* foundation=parameter(8301)) foundation->setValueNotifyingHost(0.f);\n'+anchor),encoding='utf-8')
subprocess.run([sys.executable,str(root/'patches/cp68/emit_cp68_headers.py'),'--root',str(root)],check=True)
params=(root/'Albedo-Quintessential-Synth/include/vitriol_params.hpp').read_text(encoding='utf-8')
assert 'Assignment Foundation' in params and 'add(8301,' in params
html=(root/'ui/Albedo_CP30_CP22_Landscape_3x2.html').read_text(encoding='utf-8')
assert html.count('const host=window.chrome && window.chrome.webview;')==1
reg=json.loads(re.search(r'const cp04Registry=(\{.*?\});',html).group(1))
assert len(reg['parameters'])==214 and len({p['id'] for p in reg['parameters']})==214
assert any(p['id']==8301 and p['default']==0 for p in reg['parameters'])
rows=[]
for name in ('material_factory_bank','recursive_forms_bank','morph_expansion_bank'):
    rows.extend(json.loads((root/f'Albedo-JUCE-Native/Metadata/{name}.json').read_text(encoding='utf-8')))
assert len(rows)==192 and [p['index'] for p in rows]==list(range(192))
keys=set(rows[0]['overrides'])
assert len(keys)==235 and all(set(p['overrides'])==keys and all(math.isfinite(float(v)) for v in p['overrides'].values()) for p in rows)
assert set(str(p['id']) for p in reg['parameters']).issubset(keys)
foundation=sum(float(p['overrides']['8301'])>0 for p in rows)
bounce=sum(float(p['overrides']['5013'])>0 for p in rows)
assert (foundation,bounce)==(191,84),(foundation,bounce)
report={'version':'1.0.75','gui':'approved CP75 exact native HTML and two matching JS assets','dsp':'CP72 candidate','programs':192,'native_parameters':235,'html_registry':214,'foundation_programs':foundation,'bounce_programs':bounce,'legacy_mode_fallback_index':177,'legacy_session_migration':'8301 defaults to zero before restoring saved values','overlay_sha256':hashlib.sha256(raw).hexdigest(),'source_sha256':manifest,'status':'source gate passed; Windows binary validation pending'}
(root/'CP75_Integration_QA.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print('CP75 integrated: exact GUI + 235 IDs + 192 slots + 191 Foundation + 84 Bounce')
