#!/usr/bin/env python3
"""Second-pass CP68 native-DSP rendering: isolate shrill/high-presence outliers.

Do not darken all instruments; rescue only 15 measured outliers in 152 regenerated
patches. Never modify reference family slots or host MIDI/ARP semantics.
"""
from __future__ import annotations
import pathlib,json,copy,subprocess,math,sys,statistics
import numpy as np
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parent))
from regenerate_warm_iridescent import read_banks, feature, make_tsv, TARGET_BY_ROLE
ROOT=pathlib.Path(__file__).resolve().parent
_,_,rows=read_banks(ROOT)
prior=json.loads((ROOT/'qa/CP68_WARM_IRIDESCENT_QA.json').read_text())
prior_map={p['slot']:p for p in prior['per_preset']}
flag=[i for i,q in sorted(prior_map.items()) if q['new_hi_ratio']>.22 or q['new_hi_ratio']>q['baseline_hi_ratio']+.02]
assert len(flag)>0 and len(flag)<40
assert all(rows[i]['family'] not in ('Iridescent Systems','Cellular','Subterranean Matter') for i in flag)
base={i:feature(ROOT/'auditions/cp68_final'/f'{i:03}.wav') for i in flag}
selected={i:[] for i in flag}
for variant in range(4):
    trials=[]
    for i in flag:
        q=copy.deepcopy(rows[i]);v=q['overrides'];role=q['role']
        # Four distinct routes are deliberate TIMBRAL possibilities:
        # source shape and pitch stay intact, but split/filter topology
        # suppresses high-frequency spikes in actual audio.
        v['3010']=(0,0,1,0)[variant]
        v['3011']=1  # B lowpass mapping
        v['3012']=(1,1,2,2)[variant]
        lo=(9200,6500,6300,4100)[variant]
        hi=(12000,9500,11000,6500)[variant]
        if role=='Percussion':
            lo*=1.15;hi*=1.12
        elif role=='Texture':
            lo*=1.08;hi*=1.08
        elif role in ('Keys','Pad'):lo*=.94
        v['3000']=round(min(float(v['3000']),lo),4)
        v['3003']=round(min(float(v['3003']),hi),4)
        v['3001']=round(min(float(v['3001']),24 if variant<2 else 18),4)
        v['3004']=round(min(float(v['3004']),19 if variant<2 else 14),4)
        v['3120']=round(max(-45,min(38,float(v['3120']))),4)
        v['2000']=round(min(float(v['2000']),68-(variant*3)),4)
        if variant>=2:
            v['5000']=round(float(v['5000'])*.88,4)
        trials.append(q)
    output=ROOT/'auditions'/f'outlier{variant}'
    make_tsv(trials,output.with_suffix('.tsv'))
    subprocess.run([str(ROOT/'render_cp68_any'),str(ROOT/'resources/cp67_materia_SUBSTITUTE.vtrb'),str(ROOT/'resources/cp67_waveedit_SUBSTITUTE.albw'),str(output.with_suffix('.tsv')),str(output)],check=True,stdout=subprocess.DEVNULL)
    for q in trials:
        i=q['index'];met=feature(output/f'{i:03}.wav');old=base[i]
        loudness_change=20*math.log10(max(met['rms'],1e-8)/max(old['rms'],1e-8))
        # Require audible improvement, realistic level and a sharpness ceiling.
        score=(old['hi_ratio']-met['hi_ratio'])*10
        score+=max(0,old['presence_ratio']-met['presence_ratio'])*1.5
        score-=max(0,abs(loudness_change)-5)*.20
        score-=max(0,met['crest']-max(15,old['crest']*1.10))*.02
        score-=variant*.025
        if met['rms']<.004 or met['peak']>=.99:score-=50
        selected[i].append((score,variant,met,q,loudness_change))
    print('Outlier variant',variant,'rendered',len(trials),'CP67 DSP sounds',flush=True)
result=[];chosen=0
for i in flag:
    old=base[i]
    score,variant,met,row,delta=max(selected[i],key=lambda x:x[0])
    # Never accept an improvement-free rescue, a worse high-frequency ratio,
    # or acoustic body lost by more than 8 dB.
    improved=(met['hi_ratio'] < old['hi_ratio']*.89 if old['hi_ratio']>.15 else met['hi_ratio']<old['hi_ratio']-.015)
    if score>.025 and improved and delta>-8.0:
        rows[i]=row
        dest=ROOT/'auditions/cp68_final'/f'{i:03}.wav'
        dest.write_bytes((ROOT/'auditions'/f'outlier{variant}'/f'{i:03}.wav').read_bytes())
        chosen+=1
        result.append({'index':i,'accepted':True,'variant':variant,
                      'high_before':round(old['hi_ratio'],6),'high_after':round(met['hi_ratio'],6),
                      'presence_before':round(old['presence_ratio'],6),'presence_after':round(met['presence_ratio'],6),
                      'rms_change_db':round(delta,3)})
    else:
        result.append({'index':i,'accepted':False,'reason':'No safe audible improvement in 4 routing candidates',
                       'high_before':round(old['hi_ratio'],6),'best_possible_high':round(met['hi_ratio'],6),
                       'best_volume_change_db':round(delta,3)})
paths=[ROOT/'Albedo-JUCE-Native/Metadata'/f'{b}_bank.json' for b in ('material_factory','recursive_forms','morph_expansion')]
for start,path in zip((0,64,128),paths):
    path.write_text(json.dumps(rows[start:start+64],ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
make_tsv(rows,ROOT/'CP68_final.tsv')
newm={i:feature(ROOT/'auditions/cp68_final'/f'{i:03}.wav') for i in range(192)}
prior_rows=prior['per_preset']
report={
 'checkpoint':'CP68 soft timbre outlier second pass',
 'tested_outlier_slots':flag,'rescued_slots':chosen,'candidate_audio_evaluated':len(flag)*4,
 'preserved_reference_slots':40,'nonreference_modified_slots':152,
 'baseline_mean_hi':prior['baseline_mean_high_ratio'],
 'firstpass_mean_hi':prior['selected_mean_high_ratio'],
 'final_mean_hi':round(float(np.mean([newm[i]['hi_ratio'] for i in range(192) if rows[i]['family'] not in ('Iridescent Systems','Cellular','Subterranean Matter')])),6),
 'baseline_piercing_slots':prior['significantly_harsh_baseline_count'],
 'firstpass_piercing_slots':prior['significantly_harsh_selected_count'],
 'final_piercing_slots':sum(newm[i]['hi_ratio']>.25 for i in range(192) if rows[i]['family'] not in ('Iridescent Systems','Cellular','Subterranean Matter')),
 'no_midi_or_synthesis_method_changes':True,
 'measurement_context':'0.7s C4 v.75 48k output; not full register audition or Bitwig/ASIO4ALL approval',
 'per_outlier':result}
(ROOT/'qa/CP68_WARM_OUTLIER_QA.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
print(json.dumps({k:v for k,v in report.items() if k!='per_outlier'},indent=2))
