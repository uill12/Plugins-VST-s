"""Export the audible construction paths used by the offline target matcher."""
import json,sys
from pathlib import Path
folder=Path(sys.argv[1])
rows=sum([json.loads((folder/n).read_text(encoding='utf8')) for n in ['material_factory_bank.json','recursive_forms_bank.json','morph_expansion_bank.json']],[])
methods=['Analog','Wavetable','Harmonic additive','Granular','Spectral','Physical modal','Noise','Time-warp sampler','Phase distortion','Cellular']
materials='Bronze Quiver|Hollow Glass|Copper Bloom|Bell Dust|Reed Current|Plucked Wire|Wooden Vein|Ceramic Grain|Felt Pulse|Membrane Ember|Air Column|Spring Alloy|Ice Lattice|Stone Ripple|Water Pearl|Electric Filament|Soft Machine|Sand Drift|Vowel Foam|Carbon Friction|Polyphonic Metal|Marimba Wood|Granular Resin|Light Ash|Vowel Foam|Shimmer Film|Mechanical Ember|Earth Drone|Azure Swell|Porcelain Bloom|Mineral Rain|Living Circuit'.split('|')
materials[24]='Ink Falls'
# CP59: expand source names when the CC0 Concept Tree is present. Preserve the
# original 32 material indices, and append verified 24 tables as IDs 32..55.
selection=Path('patches/cp59/concept_tree_selection.json')
if selection.is_file():
    picked=sorted(json.loads(selection.read_text(encoding='utf8'))['selected'],key=lambda x:x['id'])
    assert len(picked)==24 and [x['id'] for x in picked]==list(range(24))
    materials.extend(f"WaveEdit {x['family']} ({x['role']})" for x in picked)

# CP67's user-exported presets are authoritative and intentionally do not
# contain CP50-specific recipe dictionaries. Derive construction metadata from
# the actual 231-parameter native preset instead of altering source programs.
cp67_mode=any('recipe' not in p for p in rows)
if cp67_mode:
    assert len(rows)==192 and all('overrides' in p for p in rows)
    materials=[f'CP67 original synthesized PCM material {i}' for i in range(32)]
    materials += [f'CP67 original synthesized wavetable {i-32}' for i in range(32,56)]
out=[]
for p in rows:
    v=p['overrides']
    if 'recipe' in p:
        r=p['recipe'].copy()
    else:
        # This describes *available* native fitter controls, not claims about
        # the original missing CP67 audio or a user-auditioned timbre.
        r=dict(
            function='CP67 original synthesis architecture',
            allowedTransformations=[
                'Generator A character: 1006,1007,1008',
                'Amp attack/decay/sustain/release: 3100,3101,3102,3103',
                'Filter A cutoff: 3000',
                'Native morph XY: 2100,2101',
            ],
            source='Original CP67 native DSP with user-authorized synthesized replacement banks',
            sourceBankHashes={
                'pcm24':'10cb6a6d2d8237d12b03cc7fcbe451fb4c324792ad68393cdbf8a6ae784e6496',
                'waveedit':'1707ca6026d62773be64764a3e27af4f628d06ef63a849a5f0b6598c8cb15f09',
            },
            reconstructionBasis='actual preset overrides; parameters auto-selected by CP50 reference-note matcher',
        )
    r['function']=p['role']+' / '+r['function'];layers=[]
    for i in range(4):
        a=1000+i*32;m=int(v[str(a)])
        layers.append(dict(layer='ABCD'[i],engine=methods[m],material=materials[int(v[str(a+10)])] if m in (1,2,3,7) else None,
                           level=v[str(a+2)],semitones=v[str(a+3)],pan=v[str(a+4)],character=[v[str(a+j)] for j in (6,7,8,9)]))
    r.update(layers=layers,ampEnvelope=[v[str(j)] for j in (3100,3101,3102,3103)],filterACutoff=v['3000'],cellArpeggiator=bool(v['6020']),
             morphTree=p.get('morphTree'),generationPath=p.get('ideaPath'),
             auditionMetrics=p.get('morphTree',{}).get('renderSelection'))
    out.append(dict(slot=p['index'],name=p['name'],recipe=r))
Path(sys.argv[2]).write_text(json.dumps(out,indent=1,ensure_ascii=False),encoding='utf8')
