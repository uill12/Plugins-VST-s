#!/usr/bin/env python3
"""Recover exact user-provided CP67 text assets from zlib+base85 source payloads."""
from __future__ import annotations
import argparse,base64,hashlib,json,pathlib,zlib
def unpack(repo,out):
    manifest=json.loads((repo/'patches/cp67/payload_manifest.json').read_text(encoding='utf-8'))
    assert manifest['schema']=='cp67-payloads-v1'
    out.mkdir(parents=True,exist_ok=True)
    counts=[]
    for rec in manifest['files']:
        relative=pathlib.PurePosixPath(rec['path'])
        if relative.is_absolute() or '..' in relative.parts:raise RuntimeError('Unsafe CP67 path')
        raw=(repo/'patches/cp67/payloads'/rec['archive']).read_text(encoding='ascii')
        data=zlib.decompress(base64.b85decode(''.join(raw.split()).encode('ascii')))
        h=hashlib.sha256(data).hexdigest()
        if h!=rec['sha256'] or len(data)!=rec['bytes']:
            raise RuntimeError('CP67 exported asset hash failed: '+str(relative))
        target=out/pathlib.Path(*relative.parts)
        target.parent.mkdir(parents=True,exist_ok=True)
        target.write_bytes(data)
        counts.append({'path':rec['path'],'sha256':h,'size':len(data)})
    assert len(counts)==18
    (out/'CP67_SOURCE_VERIFIED.json').write_text(json.dumps({
      'checkpoint':'CP67 user output','files_verified':len(counts),
      'note':'Original user-provided C++/presets/QA; missing sound-bank binaries are replaced separately with newly generated assets',
      'files':counts},indent=2)+'\n',encoding='utf-8')
    print('CP67 ORIGINAL SOURCE ASSETS AUTHENTICATED:',len(counts))
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--repo',type=pathlib.Path,default=pathlib.Path('.'))
    p.add_argument('--out',type=pathlib.Path,required=True)
    a=p.parse_args();unpack(a.repo,a.out)
