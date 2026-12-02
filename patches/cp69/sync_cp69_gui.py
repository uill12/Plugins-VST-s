#!/usr/bin/env python3
"""Synchronize CP69 GUI labels, runtime descriptors and three responsive bounce knobs.

Run after CP67/CP68 HTML reconstruction and CP69 native source overlay.
Only one idempotent appended script; no full page layout regeneration or reload.
"""
from __future__ import annotations
import argparse, json, pathlib

def main():
    p=argparse.ArgumentParser();p.add_argument('--repo',type=pathlib.Path,default=pathlib.Path('.'))
    args=p.parse_args();root=args.repo.resolve()
    path=root/'ui/Albedo_CP30_CP22_Landscape_3x2.html'
    text=path.read_text(encoding='utf-8')
    assert 'cp67-cellular-controls' in text, 'CP67 GUI must be integrated before CP69'
    assert text.count('</body>')==1
    assert 'cp69-bounce' not in text
    mapping={
        'Chorus / Depth':'Stereo Delay',
        'Chorus Rate':'Delay Time',
        'Chorus Spread':'Delay Feedback',
    }
    for before,after in mapping.items():
        assert before in text,before
        text=text.replace(before,after)
    marker='const cp04Registry=';i=text.index(marker)+len(marker)
    reg,pos=json.JSONDecoder().raw_decode(text[i:])
    native=json.loads((root/'Albedo-JUCE-Native/Metadata/cp67_parameter_registry.json').read_text(encoding='utf-8'))
    base={int(d['id']):d for d in native}
    defs={int(d['id']):d for d in reg['parameters']}
    assert 5002 in defs and 5008 in defs
    for id_,name,default,unit in ((5002,'Stereo Delay Mix',27,'%'),(5003,'Stereo Delay Enabled',1,''),
                                  (5008,'Delay Time',.25,'s'),(5009,'Delay Feedback',30,'%')):
        d=defs[id_];d['name']=name;d['default']=default;d['unit']=unit
    additions=[(5013,'Bounce Amount','%',0,100,0),(5014,'Bounce Rate','Hz',2,12,5.5),
               (5015,'Bounce Damping','%',0,100,65)]
    for id_,name,unit,lo,hi,default in additions:
        assert id_ not in defs,'Do not register bounce twice'
        reg['parameters'].append(dict(id=id_,name=name,group='Corpus / Transient Articulation',
                                  unit=unit,min=lo,max=hi,default=default,stepped=False))
    text=text[:i]+json.dumps(reg,ensure_ascii=False,separators=(',',':'))+text[i+pos:]
    bounce=(root/'patches/cp69/cp69_bounce_controls.js').read_text(encoding='utf-8')
    assert '</script>' not in bounce.lower()
    text=text.replace('</body>','<script id="cp69-bounce-controls">\n'+bounce+'\n</script>\n</body>')
    path.write_text(text,encoding='utf-8')
    verify=path.read_text(encoding='utf-8')
    rr,_=json.JSONDecoder().raw_decode(verify[verify.index(marker)+len(marker):])
    parsed={int(d['id']):d for d in rr['parameters']}
    assert all(parsed[id]['name']==name for id,name in ((5008,'Delay Time'),(5009,'Delay Feedback'),(5013,'Bounce Amount'),(5014,'Bounce Rate'),(5015,'Bounce Damping')))
    assert verify.count('cp69-bounce-controls')==1 and 'Chorus Rate' not in verify and 'Chorus Spread' not in verify
    print('CP69 GUI: replaced chorus labels with stereo delay, 3 native bounce knobs, no page rerender')
if __name__=='__main__':main()
