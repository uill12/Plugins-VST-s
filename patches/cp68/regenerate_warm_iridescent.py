#!/usr/bin/env python3
"""Albedo CP68 quality-first preset regeneration; preserve 40 reference voices.

Primary root: Iridescent Systems; secondaries Cellular and Subterranean Matter.
Candidate synthesis is judged by *actual CP67 native DSP WAVs*, not JSON distance.
Goal: reduce aggressive upper-band content/transients without darkening all roles.
"""
from __future__ import annotations
import argparse, collections, copy, hashlib, json, math, pathlib, subprocess
import numpy as np
from scipy.io import wavfile
ROOTS=('Iridescent Systems','Cellular','Subterranean Matter')
ROOT_PRIORITY=(0.55,0.18,0.27)
BANKS=('material_factory','recursive_forms','morph_expansion')
TARGET_BY_ROLE={'Bass':.085,'Lead':.13,'Pad':.115,'Pluck':.19,'Keys':.15,'Percussion':.31,'Drone':.105,'Texture':.30}
MIN_RMS=.004

def lerp(a,b,t):return a*(1-t)+b*t
def clamp(x,lo,hi):return max(lo,min(hi,x))
def read_banks(root):
    paths=[root/'Albedo-JUCE-Native/Metadata'/f'{x}_bank.json' for x in BANKS]
    banks=[json.loads(p.read_text(encoding='utf-8')) for p in paths]
    presets=[r for b in banks for r in b]
    assert len(presets)==192 and [p['index'] for p in presets]==list(range(192))
    assert collections.Counter(p['family'] for p in presets if p['family'] in ROOTS)=={'Iridescent Systems':16,'Subterranean Matter':16,'Cellular':8}
    return paths,banks,presets

def choose_donor(roots,role,idx,rotation):
    exact=[d for d in roots if d['role']==role]
    assert exact,(role,'no reference instruments of this role')
    exact.sort(key=lambda d:d['index'])
    return exact[(idx*5+rotation)%len(exact)]

def candidate(row,references,variant):
    idx=row['index']; role=row['role']; original=row['overrides'];v=dict(original)
    donors={family:choose_donor(references[family],role,idx,variant+2*i) for i,family in enumerate(ROOTS)}
    I,C,S=(donors[k]['overrides'] for k in ROOTS)
    # Primary colored harmonic body from Iridescent Systems, motion signature
    # from Cellular, substantial low/mid material from Subterranean Matter.
    # These are *relative targets*, preserving original synthesis method and role.
    amounts=(.18,.30,.43,.56)[variant]
    def transfer(k,donor,t,lower=None,upper=None):
        a=float(v[k]);b=float(donor[k]);value=lerp(a,b,t)
        v[k]=round(clamp(value,lower if lower is not None else -1e20,upper if upper is not None else 1e20),5)
    # Source signature: sonic character (not an arbitrary clone of donor engine).
    # Keep primary engine method, pitch, material reference and source ON state.
    for e in range(4):
        b=1000+32*e
        if not v[str(b+1)] or float(v[str(b+2)])<=0:continue
        method=int(v[str(b)])
        # Independent, method-aware character mapping to prevent a global bright family color.
        if method in (0,1,8,9):
            transfer(str(b+6),I,amounts*.45,lower=6,upper=82)
            v[str(b+6)]=round(v[str(b+6)]*(1-.15*amounts),5)
        elif method in (2,4):
            # Additive/spectral tilt: lower character 2 -> steeper harmonic tilt.
            v[str(b+7)]=round(clamp(float(v[str(b+7)])*(1-(.18+.20*amounts)),4,80),5)
            transfer(str(b+6),I,amounts*.23,lower=7,upper=85)
        elif method==6:
            # Less high-passed white noise, retain narrow stochastic excitation.
            v[str(b+6)]=round(clamp(float(v[str(b+6)])*(1-(.20+.28*amounts)),1,65),5)
        elif method==5:
            # More physical damping, less brittle sustain, while retaining the resonator.
            v[str(b+7)]=round(clamp(float(v[str(b+7)])+amounts*12,0,90),5)
        else:
            transfer(str(b+6),I,amounts*.20,lower=5,upper=88)
        if method in (1,8):v[str(b+8)]=round(clamp(float(v[str(b+8)])*(1-amounts*.22),0,93),5)
        # Keep the excitation ring but round piercing attacks (percussion needs punch).
        if role in ('Lead','Pluck','Keys','Percussion'):
            v[str(b+14)]=round(lerp(float(v[str(b+14)]),41 if role!='Percussion' else 46,amounts*.28),5)
        # Source-local resonance: avoid thin ringing peaks, not all-body low pass.
        fkey=str(b+24)
        if int(v.get(str(b+22),0)) and fkey in v:
            v[fkey]=round(clamp(float(v[fkey])*(1-amounts*.22),0,42),5)
    # Explicit root blending: Iridescent sets color, Cellular is movement,
    # Subterranean provides body/depth. The family remains the endpoint identity.
    transfer('2000',I,amounts*.42,lower=10,upper=75)
    v['2000']=round(min(float(v['2000']),float(original['2000'])*(1-.16*amounts)),5)
    transfer('2100',I,amounts*.27,lower=0,upper=100)
    transfer('2101',S,amounts*.26,lower=0,upper=100)
    transfer('4006',C,amounts*.27,lower=0,upper=85)
    transfer('4007',C,amounts*.30,lower=0,upper=100)
    transfer('4001',C,amounts*.16,lower=0,upper=85)
    transfer('3102',S,amounts*.24,lower=5,upper=100)
    transfer('3103',S,amounts*.18,lower=.01,upper=18)
    transfer('5004',I,amounts*.15,lower=0,upper=42)
    transfer('5006',S,amounts*.16,lower=0,upper=35)
    # Suppress *harshness* on the actual audio path. Avoid filtering all roles
    # to one identical cutoff; source family and role influence the target.
    target=TARGET_BY_ROLE[role]
    role_scale={'Bass':.72,'Lead':1.,'Pad':.90,'Pluck':1.13,'Keys':1.,'Percussion':1.45,'Drone':.77,'Texture':1.52}[role]
    ref_cut=float(I['3000'])*.7+float(S['3000'])*.3
    current=float(v['3000'])
    lowpass_target=clamp(lerp(current,ref_cut,amounts*.58),500*role_scale,8500*role_scale)
    v['3000']=round(clamp(current*(1-.28*amounts),350,17000) if lowpass_target>=current else lerp(current,lowpass_target,amounts*.72),5)
    # When A filter is HP/formant/comb, the same cut-off change can INCREASE
    # stridency; for strongest variants explicitly try a true lowpass/ladder.
    if variant>=2 and int(v['3010']) in (2,3,4):v['3010']=1 if idx%2 else 0
    if int(v['3012'])==0 and variant>=2:
        v['3011']=1  # B=lowpass, remove parallel full-band escape
        v['3003']=round(clamp(lerp(float(v['3003']),float(I['3003'])*.42,amounts*.8),900,12500),5)
    else:
        v['3003']=round(clamp(float(v['3003'])*(1-.16*amounts),800,20000),5)
    for k in ('3001','3004'):
        v[k]=round(clamp(lerp(float(v[k]),float(S[k]),amounts*.38),0,32 if k=='3001' else 23),5)
    for k in ('3002','3005'):
        v[k]=round(clamp(float(v[k])*(1-amounts*.3),0,12),5)
    # Decouple excessive positive filter-envelope opening from the transient.
    v['3120']=round(clamp(float(v['3120'])*(1-amounts*.37),-100,60),5)
    # Attack rounding: small enough to retain a pluck/strike identity.
    if role in ('Pluck','Percussion','Lead'):
        atk=float(v['3100'])
        v['3100']=round(clamp(max(atk, .001+(.0025 if role=='Percussion' else .004)*amounts),.001,8),5)
    v['5000']=round(clamp(float(v['5000'])*(1-.15*amounts),0,100),5)
    # Do not touch note-off/arp timing, pitch, methods, program indices,
    # registered host ID topology, or new source material selections.
    for k in ('1000','1032','1064','1096','6020','6021','6024','6027','6029','6030','6031','6032','3110','3111','3131'):
        assert v[k]==original[k],(idx,k)
    assert v != original
    return v, {k:donors[k]['index'] for k in ROOTS}

def make_tsv(rows,path):
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_text(''.join(str(p['index'])+' '+' '.join(k+' '+format(float(val),'.9g') for k,val in p['overrides'].items())+'\n' for p in rows),encoding='utf-8')

def feature(path):
    sr,w=wavfile.read(path)
    if sr!=48000:raise RuntimeError('Need original 48kHz candidate renderer')
    a=w.astype(np.float64)/32768.;mono=a.mean(axis=1);peak=float(np.max(np.abs(a)))
    rms=float(np.sqrt(np.mean(a*a)))
    n=2048;chunk=np.lib.stride_tricks.sliding_window_view(mono,n)[::1024];power=np.abs(np.fft.rfft(chunk*np.hanning(n),axis=1))**2
    fr=np.fft.rfftfreq(n,1/sr);p=power.mean(axis=0)
    def band(lo,hi):return p[(fr>=lo)&(fr<hi)].sum()
    high=band(4400,19000);body=band(110,4400)
    t=(high/(body+high+1e-18))
    narrow=band(2300,7800)/(body+high+1e-18)
    centroid=float((fr*p).sum()/(p.sum()+1e-18))
    crest=float(np.max(np.abs(mono))/(np.sqrt(np.mean(mono**2))+1e-15))
    # Frequency shape used to penalize collapsing all patches to same timbre.
    bins=np.geomspace(90,14500,19)
    b=np.array([p[(fr>=bins[i])&(fr<bins[i+1])].sum() for i in range(len(bins)-1)])
    log_b=np.log1p(b/(max(b.sum(),1e-15))*300)
    log_b-=np.mean(log_b)
    return {'peak':peak,'rms':rms,'hi_ratio':float(t),'presence_ratio':float(narrow),'centroid':centroid,'crest':crest,'signature':log_b}

def evaluate(a,b,role,variant):
    target=TARGET_BY_ROLE[role]
    h=a['hi_ratio'];new=b['hi_ratio']
    if b['rms']<MIN_RMS:return -1e4
    if b['peak']>=.992:return -900
    # Balanced penalty. If baseline was extremely bright, demand a substantial
    # shift; if already gentle, preserve tone/clarity, no forced darkness.
    hard_limit=max(target*.90,h*(.72 if h>.27 else .90))
    treble=max(0,new-hard_limit)*14
    harsh=max(0,b['presence_ratio']-max(a['presence_ratio']*.92,.075))*2
    volume_drop=max(0,20*math.log10(max(a['rms'],1e-9)/max(b['rms'],1e-9))-2.0)*.055
    volume_up=max(0,20*math.log10(max(b['rms'],1e-9)/max(a['rms'],1e-9))-2.7)*.05
    # Preserve playable transients, but remove brittle spikes.
    newcrest=b['crest'];crest=max(0,newcrest-max(10,a['crest']*1.1))*.018
    timbre_dist=float(np.linalg.norm(a['signature']-b['signature']))
    collapsed=max(0,timbre_dist-6.5)*.095
    # Soft default. Do not overshoot perceived brightness or erase each original.
    score=(min(1,max(0,h-new)*2.5) if h>.10 else max(0,.1-abs(h-new))*.1)
    score+=max(0,min(2.5,timbre_dist))*.052
    score-=treble+harsh+volume_drop+volume_up+crest+collapsed
    score-=variant*.01 # prefer gentler editing if sound is otherwise similar
    return score

def main():
    ar=argparse.ArgumentParser();ar.add_argument('--root',type=pathlib.Path,required=True)
    ar.add_argument('--renderer',type=pathlib.Path,required=True)
    ar.add_argument('--variants',type=int,default=4)
    args=ar.parse_args();root=args.root.resolve();paths,banks,original=read_banks(root)
    assert args.variants==4
    references={k:[r for r in original if r['family']==k] for k in ROOTS}
    ref_indices={r['index'] for v in references.values() for r in v};assert len(ref_indices)==40
    base_audio=root/'auditions/baseline';assert len(list(base_audio.glob('*.wav')))==192
    base_metrics={i:feature(base_audio/f'{i:03}.wav') for i in range(192)}
    proposed={};features={};donors={}
    for variant in range(args.variants):
        rows=[]; maps={}
        for row in original:
            if row['index'] in ref_indices:rows.append(copy.deepcopy(row));continue
            new=copy.deepcopy(row)
            new['overrides'],maps[row['index']]=candidate(row,references,variant)
            rows.append(new)
        path=root/'auditions'/f'candidate{variant}'
        make_tsv(rows,path.with_suffix('.tsv'))
        subprocess.run([str(args.renderer),str(root/'resources/cp67_materia_SUBSTITUTE.vtrb'),str(root/'resources/cp67_waveedit_SUBSTITUTE.albw'),str(path.with_suffix('.tsv')),str(path)],check=True,stdout=subprocess.DEVNULL)
        proposed[variant]=rows;donors[variant]=maps
        features[variant]={i:feature(path/f'{i:03}.wav') for i in range(192) if i not in ref_indices}
        print('Evaluated actual native DSP',variant,flush=True)
    picked=copy.deepcopy(original);auditions=root/'auditions/cp68_final';auditions.mkdir(parents=True,exist_ok=True)
    report=[];outcome=collections.Counter()
    for i,row in enumerate(original):
        if i in ref_indices:
            src=base_audio/f'{i:03}.wav';dest=auditions/src.name;dest.write_bytes(src.read_bytes());continue
        baseline=base_metrics[i]
        scores=[]
        for variant in range(args.variants):
            metr=features[variant][i]
            scores.append((evaluate(baseline,metr,row['role'],variant),variant,metr))
        scores.sort(key=lambda x:(x[0],-x[1]),reverse=True)
        score,sel,metric=scores[0]
        picked[i]=proposed[sel][i]
        # Additional metadata in a separate QA report; do not invent native IDs.
        outcome[sel]+=1
        src=root/'auditions'/f'candidate{sel}'/f'{i:03}.wav';(auditions/src.name).write_bytes(src.read_bytes())
        report.append({'slot':i,'family':row['family'],'role':row['role'],'name':row['name'],
           'donor_slots':donors[sel][i],'iridescent_priority_weight':.55,
           'variant':sel,'score':round(score,5),'baseline_hi_ratio':round(baseline['hi_ratio'],5),
           'new_hi_ratio':round(metric['hi_ratio'],5),'baseline_presence_ratio':round(baseline['presence_ratio'],5),
           'new_presence_ratio':round(metric['presence_ratio'],5),'baseline_rms':round(baseline['rms'],6),
           'new_rms':round(metric['rms'],6),'peak':round(metric['peak'],6),
           'changed_parameter_count':sum(row['overrides'][k]!=picked[i]['overrides'][k] for k in row['overrides'])})
    if len(report)!=152:raise RuntimeError(len(report))
    assert all(picked[i]==original[i] for i in ref_indices)
    assert [p['index'] for p in picked]==[p['index'] for p in original]
    assert all(p['name']==original[i]['name'] and p['role']==original[i]['role'] and p['family']==original[i]['family'] for i,p in enumerate(picked))
    # Target native values stay on the exact published CP67 231-parameter schema.
    defs={str(d['id']):d for d in json.loads((root/'dsp/parameters_cp67.json').read_text())}
    for r in picked:
        for k,val in r['overrides'].items():
            d=defs[k]
            if not d['min']<=val<=d['max']:raise RuntimeError(('invalid',r['index'],k,val))
            if d.get('stepped') and val!=round(val):raise RuntimeError(('stepped',r['index'],k,val))
    for path,bank in zip(paths,banks):
        idxs=[r['index'] for r in bank];path.write_text(json.dumps([picked[i] for i in idxs],ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    make_tsv(picked,root/'CP68_final.tsv')
    ratio=[x['new_hi_ratio'] for x in report];previous=[x['baseline_hi_ratio'] for x in report]
    report_data={'checkpoint':'CP68 warm iridescent recombination','goal':'Less strident; quality-first actual native DSP candidate comparison',
        'source_preserved':'Original user CP67 DSP+sound substitutes; only 152 nonreference preset parameter vectors change',
        'reference_families':list(ROOTS),'iridescent_weight':.55,'reference_presets_untouched':40,
        'presets_regenerated':len(report),'candidate_voices_rendered':152*args.variants,
        'candidate_variants_per_preset':args.variants,'role_specific_brightness_target':TARGET_BY_ROLE,
        'high_band_definition':'4.4–19 kHz energy / 110Hz–19kHz energy, C4 at 48k native 0.7s rendered',
        'baseline_mean_high_ratio':round(float(np.mean(previous)),5),
        'selected_mean_high_ratio':round(float(np.mean(ratio)),5),
        'baseline_median_high_ratio':round(float(np.median(previous)),5),
        'selected_median_high_ratio':round(float(np.median(ratio)),5),
        'significantly_harsh_baseline_count':sum(x>.25 for x in previous),
        'significantly_harsh_selected_count':sum(x>.25 for x in ratio),
        'selection_counts':dict(outcome),'rendered_notes_are_validation_not_full_daw_approval':True,
        'render_midi_note':'C4 vel 0.75 0.35s sustain/0.35s release, 48kHz',
        'per_preset':report}
    (root/'qa/CP68_WARM_IRIDESCENT_QA.json').write_text(json.dumps(report_data,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    print(json.dumps({k:v for k,v in report_data.items() if k!='per_preset'},indent=2))
if __name__=='__main__':main()
