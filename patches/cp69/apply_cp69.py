#!/usr/bin/env python3
"""CP69: tonal semi-generative / orchestral physical / spring-bounce / delay.

Run after CP67 import and CP68 original preset/header overlay, before CMake refresh.
Strict source anchors; plugin IDs and all existing parameter IDs remain stable.
The previous chorus state has *explicitly changed meaning* to an actual stereo delay.
"""
from __future__ import annotations
import argparse, copy, hashlib, json, math, pathlib, re, subprocess, sys

BANKS=('material_factory','recursive_forms','morph_expansion')
ROOTS=('Iridescent Systems','Cellular','Subterranean Matter')
ORCHESTRAL={
 'Bass':'Contrabass / low bowed strings',
 'Lead':'Solo viola and English horn',
 'Pad':'Chamber strings sul tasto',
 'Pluck':'Orchestral harp and pizzicato strings',
 'Keys':'Celesta and harp harmonics',
 'Percussion':'Orchestral timpani and soft mallets',
 'Drone':'Cello / contrabass ensemble',
 'Texture':'String harmonics and bowed overtone clouds',
}
def rep(src,old,new,name):
    n=src.count(old)
    if n!=1:raise RuntimeError(f'{name}: expected 1 source anchor, got {n}: {old[:100]}')
    return src.replace(old,new,1)
def patch_native(root):
    dsp=root/'Albedo-Quintessential-Synth/src/vitriol_dsp.cpp'
    h=root/'Albedo-Quintessential-Synth/include/vitriol_dsp.hpp'
    params=root/'Albedo-Quintessential-Synth/include/vitriol_params.hpp'
    a=dsp.read_text(encoding='utf-8');b=h.read_text(encoding='utf-8');p=params.read_text(encoding='utf-8')
    p=rep(p,'"Chorus / Depth"','"Stereo Delay"','effect name')
    p=rep(p,'add(5008,"Chorus Rate","Spatium & Transform",.02,6,.17,"Hz");',
          'add(5008,"Delay Time","Spatium & Transform",.02,6,.25,"s");','time control')
    p=rep(p,'add(5009,"Chorus Spread","Spatium & Transform",0,100,70,"%");',
          'add(5009,"Delay Feedback","Spatium & Transform",0,100,30,"%");','feedback control')
    # Add NEW IDs only at descriptor array END, preserving positional host index of CP67 controls.
    hook=' add(4007,"Cellular Glide","Motus & Cellular",0,100,35,"%");'
    p=rep(p,hook,hook+'''
 // CP69 appended host automation: underdamped amplitude articulation, default bypass.
 add(5013,"Bounce Amount","Corpus / Transient Articulation",0,100,0,"%");
 add(5014,"Bounce Rate","Corpus / Transient Articulation",2,12,5.5,"Hz");
 add(5015,"Bounce Damping","Corpus / Transient Articulation",0,100,65,"%");''','bounce definitions')
    b=rep(b,'uint64_t age=0;double freq=', 'uint64_t age=0;double bounceTime=0,bounceDecay=1;double freq=','voice timing')
    b=rep(b,'double fxSatMix_=0,fxChorusMix_=0,fxRevMix_=0,fxDiffMix_=0,fxSmoothAlpha_=1,chorusPhase_=0,chorusInc_=0;',
          'double fxSatMix_=0,fxDelayMix_=0,fxRevMix_=0,fxDiffMix_=0,fxSmoothAlpha_=1,bounceDecayCoef_=1;\n double delayLagOld_=0,delayLagTarget_=0,delayCrossfade_=1;', 'delay mix state')
    b=rep(b,'struct Delay {std::vector<double> buf;size_t pos=0;void sizeTo(size_t n);double read(double lag)const;double tick(double input);void clear();};',
          'struct Delay {std::vector<double> buf;size_t pos=0,valid=0;void sizeTo(size_t n);double read(double lag)const;double tick(double input);void clear();};', 'constant-time delay invalidation metadata')
    b=rep(b,'struct ChannelFX { Delay chorus;Allpass diffuse[4],inputDiffuse[2];double satPrevS=0,satPrevF=0; };',
          'struct ChannelFX { Delay stereoDelay;Allpass diffuse[4],inputDiffuse[2];double delayLP=0,satPrevS=0,satPrevF=0; };', 'channel effect buffer')
    a=rep(a,'f.chorus.sizeTo(size_t(fs_*.075)+8);','f.stereoDelay.sizeTo(size_t(std::ceil(fs_*6.10))+16);f.delayLP=0.;','preallocated delay')
    a=rep(a,'void Synth::Delay::sizeTo(size_t n){buf.assign(std::max(size_t(16),n),0.0);pos=0;}',
          'void Synth::Delay::sizeTo(size_t n){buf.assign(std::max(size_t(16),n),0.0);pos=valid=0;}', 'initialize delay valid count')
    a=rep(a,'void Synth::Delay::clear(){std::fill(buf.begin(),buf.end(),0.0);pos=0;}',
          'void Synth::Delay::clear(){pos=valid=0;} // CP69 RT-safe logical zero; stale samples are never read', 'RT-safe logical delay reset')
    a=rep(a,'double Synth::Delay::read(double lag)const{\n if(buf.empty())return 0;',
          'double Synth::Delay::read(double lag)const{\n if(buf.empty()||lag+2.>=double(valid))return 0.;', 'bounded valid delay reads')
    a=rep(a,'double Synth::Delay::tick(double x){if(buf.empty())return 0;buf[pos]=x;pos=(pos+1)%buf.size();return x;}',
          'double Synth::Delay::tick(double x){if(buf.empty())return 0;buf[pos]=x;pos=(pos+1)%buf.size();if(valid<buf.size())++valid;return x;}', 'advance delay overwrite frontier')
    a=rep(a,'clearFxState();fxSatMix_=fxChorusMix_=fxRevMix_=fxDiffMix_=0;chorusPhase_=0;',
          'clearFxState();fxSatMix_=fxDelayMix_=fxRevMix_=fxDiffMix_=0;delayLagOld_=delayLagTarget_=0;delayCrossfade_=1.;','reset effect')
    a=rep(a,'for(auto& f:fx_){f.chorus.clear();for(auto& a:f.diffuse)a.clear();for(auto& a:f.inputDiffuse)a.clear();f.satPrevS=0;f.satPrevF=0;}',
          'for(auto& f:fx_){f.stereoDelay.clear();f.delayLP=0.;for(auto& a:f.diffuse)a.clear();for(auto& a:f.inputDiffuse)a.clear();f.satPrevS=0;f.satPrevF=0;}','clear effect')
    a=rep(a,' chorusInc_=get(5008)/fs_;\n','', 'remove chorus oscillator')
    a=rep(a,' fxSmoothAlpha_=1.-std::exp(-1./(fs_*.010));',
          ' fxSmoothAlpha_=1.-std::exp(-1./(fs_*.010));\n const double nextDelayLag=clamp(get(5008),.02,6.)*fs_;\n if(delayLagTarget_<=0.){delayLagOld_=delayLagTarget_=nextDelayLag;delayCrossfade_=1.;}\n else if(std::abs(nextDelayLag-delayLagTarget_)>.5){\n  delayLagOld_=(delayCrossfade_<.5?delayLagOld_:delayLagTarget_);\n  delayLagTarget_=nextDelayLag;delayCrossfade_=0.;\n }','delay time crossfade scheduling')
    a=rep(a,'const double tCh=get(5003)>.5?clamp((get(5002)+space*10.)*.01,0.,1.):0.;',
          'const double tDelay=get(5003)>.5?clamp((get(5002)+space*10.)*.01,0.,1.):0.;','delay wet')
    a=rep(a,'fxSatMix_+=(tSat-fxSatMix_)*a;fxChorusMix_+=(tCh-fxChorusMix_)*a;fxRevMix_+=(tRev-fxRevMix_)*a;fxDiffMix_+=(tDif-fxDiffMix_)*a;',
          'fxSatMix_+=(tSat-fxSatMix_)*a;fxDelayMix_+=(tDelay-fxDelayMix_)*a;fxRevMix_+=(tRev-fxRevMix_)*a;fxDiffMix_+=(tDif-fxDiffMix_)*a;', 'smooth delay')
    a=rep(a,'if(k==1)for(auto& f:fx_)f.chorus.clear();','if(k==1)for(auto& f:fx_){f.stereoDelay.clear();f.delayLP=0.;}', 'delay reactivation')
    i=a.find(' // 2. Chorus: two quadrature-offset voices per channel, phase-continuous rate changes')
    j=a.find(' // 3. Reverb: 8-line stereo feedback delay network',i)
    if i<0 or j<0 or j-i>1700:raise RuntimeError('Cannot locate chorus DSP section')
    delay=''' // 2. CP69 stereo feedback delay (genuine time-domain echoes, NOT chorusing).
 // Host IDs 5002/5003 preserve wet/bypass; 5008 is now seconds, 5009 feedback.
 // All delay buffers are allocated in prepare; feedback is band-limited and bounded.
 if(settle(1,fxDelayMix_,tDelay)){
  const double fade=delayCrossfade_;
  const double lag=delayLagTarget_;
  const double feedback=clamp(get(5009)*.0082,0.,.82);
  const double dry[2]={l,r};
  double taps[2]{};
  for(int c=0;c<2;c++){
   auto& f=fx_[c];
   const double samples=std::min(lag*(c==0?1.:1.013),double(f.stereoDelay.buf.size()-4));
   taps[c]=f.stereoDelay.read(samples);
   if(fade<1.){
    const double oldLag=std::min(delayLagOld_*(c==0?1.:1.013),double(f.stereoDelay.buf.size()-4));
    const double a=clamp(fade,0.,1.);
    taps[c]=lerp(f.stereoDelay.read(oldLag),taps[c],a);
   }
   f.delayLP+=.24*(taps[c]-f.delayLP); // warm, stable low-pass in feedback path
  }
  delayCrossfade_=std::min(1.,delayCrossfade_+1./std::max(1.,fs_*.025));
  for(int c=0;c<2;c++){
   auto& f=fx_[c];
   const double loop=clamp(dry[c]+feedback*(.89*f.delayLP+.11*fx_[1-c].delayLP),-4.,4.);
   f.stereoDelay.tick(loop);
   *io[c]=lerp(dry[c],clamp(taps[c]*.84,-3.,3.),fxDelayMix_);
  }
 }
'''
    a=a[:i]+delay+a[j:]
    a=rep(a,'voice->note=n;voice->ch=channel;voice->velocity=vel;voice->age=++ageCounter_;',
          'voice->note=n;voice->ch=channel;voice->velocity=vel;voice->age=++ageCounter_;voice->bounceTime=0.;voice->bounceDecay=1.;', 'bounce reset')
    a=rep(a,'v.cellValue=0;v.caBits=1u<<16;v.age=0;v.random=0x18953u;',
          'v.cellValue=0;v.caBits=1u<<16;v.age=0;v.bounceTime=0.;v.bounceDecay=1.;v.random=0x18953u;', 'bounce global reset')
    a=rep(a,' voiceAttackDelta_=1./(std::max(.001,get(3100))*srInternal);',
          ' bounceDecayCoef_=std::exp(-(1.5+clamp(get(5015)*.01,0.,1.)*8.)/srInternal);\n voiceAttackDelta_=1./(std::max(.001,get(3100))*srInternal);', 'precompute bounce damping per block')
    a=rep(a,'double gain=env*v.velocityGain*(1.+depth*.12*(v.cellValue-.5))*inverse;',
'''double gain=env*v.velocityGain*(1.+depth*.12*(v.cellValue-.5))*inverse;
 // CP69: pitch-stable underdamped pluck articulation. Default amount=0 exact bypass.
 // Per-voice phase is reset on note-on; no sequencer, retrigger or pitch drift.
 const double bounce=clamp(get(5013)*.01,0.,1.);
 if(bounce>0.){
  const double time=v.bounceTime;
  const double freq=clamp(get(5014),2.,12.);
  const double spring=.5+.5*fastSinCycles(time*freq+.25);
  gain*=clamp(1.-bounce*.085+bounce*.55*v.bounceDecay*spring,.74,1.55);
  v.bounceDecay*=bounceDecayCoef_;
 }
 v.bounceTime+=1./sr;''','bouncy amplitude')
    assert 'Chorus:' not in a and 'f.chorus' not in a and 'Chorus Rate' not in p and 'Chorus Spread' not in p
    params.write_text(p,encoding='utf-8');h.write_text(b,encoding='utf-8');dsp.write_text(a,encoding='utf-8')
    return [str(params),str(h),str(dsp)]


def update_presets(repo):
    meta=repo/'Albedo-JUCE-Native/Metadata'
    paths=[meta/(s+'_bank.json') for s in BANKS]
    banks=[json.loads(p.read_text(encoding='utf-8')) for p in paths]
    rows=sum(banks,[])
    assert len(rows)==192 and [r['index'] for r in rows]==list(range(192))
    profile={'Bass':(.16,.13,46), 'Lead':(.22,.22,52),'Pad':(.18,.24,61),
             'Pluck':(.13,.18,68),'Keys':(.17,.16,57),'Percussion':(.08,.11,43),
             'Drone':(.19,.27,75),'Texture':(.17,.25,71)}
    changed=[];plucks=0;physical=0;refchanged=0
    for row in rows:
        i=row['index'];role=row['role'];v=row['overrides'];before=dict(v)
        is_ref=row['family'] in ROOTS
        # Priority sonic reference: Max Cooper-like, evolving TONAL instruments,
        # independent timbral motion and expressive dynamics, not copied audio.
        if not is_ref:
            depth,motion,glide=profile[role]
            v['4006']=round(min(78.,max(float(v['4006']),6.+motion*32.+(i%5)*1.4)),5)
            v['4007']=round(min(95.,max(float(v['4007']),glide)),5)
            v['4001']=round(min(42.,max(float(v['4001']),6.+depth*33.)),5)
            v['2005']=round(min(78.,max(float(v['2005']),34.+(i%7)*2.)),5)
            v['2000']=round(min(float(v['2000']),69. if role in ('Lead','Texture','Percussion') else 73.),5)
        # Current chorus ID retains host state, now has actual audible delay.
        # Set a conservative stereo echo balance; 5008 is seconds, 5009 feedback.
        delay_mix={'Bass':9,'Lead':17,'Pad':17,'Pluck':17,'Keys':14,
                   'Percussion':10,'Drone':22,'Texture':19}[role]
        if bool(v['5003']):
            v['5002']=round(min(max(float(v['5002']),delay_mix-5),delay_mix+7),5)
        t={'Bass':.205,'Lead':.29,'Pad':.43,'Pluck':.162,'Keys':.235,
           'Percussion':.132,'Drone':.54,'Texture':.36}[role]
        v['5008']=round(t+(i%4)*.014,5)
        v['5009']=float({'Bass':24,'Lead':34,'Pad':36,'Pluck':27,'Keys':25,
                         'Percussion':20,'Drone':42,'Texture':35}[role]+i%5)
        # Native host controls CP69 appended at END, so CP67's 231 IDs stay stable.
        v['5013']=0.;v['5014']=5.5;v['5015']=65.
        if role=='Pluck':
            plucks+=1
            # Elastic and percussive, no global arp, independent of the echo FX.
            v['5013']=float(49+(i*7)%31)
            v['5014']=round(4.25+(i%7)*.57,5)
            v['5015']=float(49+(i*3)%25)
            v['3100']=round(min(.012,max(.0015,float(v['3100']))),5)
            v['3101']=round(min(.62,max(.15,float(v['3101']))),5)
            v['3102']=round(min(12.,float(v['3102'])),5)
            v['2003']=round(min(79.,max(52.,float(v['2003']))),5)
        # Orchestral signal design targets on actual physical/modal (method=5)
        # engines; no sample-library cloning or copyrighted orchestral recordings.
        if not is_ref:
            emethods=[e for e in range(4) if int(v[str(1000+32*e)])==5 and int(v[str(1001+32*e)])==1]
            if emethods:
                physical+=1
                row['cp69_orchestral_model_reference']=ORCHESTRAL[role]
                for e in emethods:
                    b=1000+32*e
                    targets={'Bass':(36,22,39,28),'Lead':(42,13,39,22),
                             'Pad':(28,10,45,35),'Pluck':(47,41,29,24),
                             'Keys':(46,49,22,30),'Percussion':(48,55,19,34),
                             'Drone':(27,8,48,30),'Texture':(36,14,44,33)}[role]
                    for offset,value in zip((6,7,8,9),targets):
                        k=str(b+offset);v[k]=round(float(v[k])*.45+value*.55,5)
                if role in ('Pad','Drone'):
                    v['3100']=round(max(float(v['3100']),.085),5)
                    v['3103']=round(max(float(v['3103']),1.45),5)
        row['cp69_timbre_influence']={
            'primary':'Max Cooper-inspired tonal sound-design principles (no source audio copied)',
            'timbre':'Iridescent Systems','depth':'Subterranean Matter',
            'motion':'Cellular','acoustic_preference':'orchestral physical models',
            'baroque_excluded':True,'chorus_replaced_by_stereo_delay':True,
            'pluck_bounce':role=='Pluck'}
        if before!=v:changed.append(i)
        if is_ref and before!=v:refchanged+=1
    assert plucks==25 and len(changed)==192
    assert refchanged>0  # all 40 refs now use delay; plucks explicitly bouncy
    for path,b in zip(paths,(rows[:64],rows[64:128],rows[128:])):
        path.write_text(json.dumps(b,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    return {'programs':192,'updated':len(changed),'plucks_with_bounce':plucks,
        'physical_orchestral_timbre_references':physical,
        'reference_family_programs_touched_for_delay_and_bounce':refchanged}


def main():
    ap=argparse.ArgumentParser();ap.add_argument('--repo',type=pathlib.Path,default=pathlib.Path('.'))
    ap.add_argument('--report',type=pathlib.Path,default=pathlib.Path('CP69_Integration_QA.json'))
    a=ap.parse_args();repo=a.repo.resolve()
    if not (repo/'Albedo-Quintessential-Synth/src/vitriol_dsp.cpp').exists():raise RuntimeError('CP67/68 reconstructed DSP missing')
    cmake=repo/'Albedo-JUCE-Native/CMakeLists.txt'
    source=cmake.read_text(encoding='utf-8')
    assert 'VERSION 1.0.68' in source
    native=patch_native(repo)
    preset=update_presets(repo)
    subprocess.run([sys.executable,str(repo/'patches/cp68/emit_cp68_headers.py'),'--root',str(repo)],check=True)
    text=rep(source,'project(AlbedoJUCE VERSION 1.0.68 LANGUAGES C CXX RC)',
                  'project(AlbedoJUCE VERSION 1.0.69 LANGUAGES C CXX RC)','CP69 version')
    cmake.write_text(text,encoding='utf-8')
    descriptors=(repo/'Albedo-Quintessential-Synth/include/vitriol_params.hpp').read_text(encoding='utf-8')
    for token in ('Delay Time','Delay Feedback','Bounce Amount','Bounce Rate','Bounce Damping'):
        assert token in descriptors
    report={'checkpoint':'CP69 experimental','version':'1.0.69',
        'user_influence':'Max Cooper-like tonal sound design is major, not a specific recording clone',
        'acoustic_sound_design':'orchestral source character preferred to generic percussion/mallet references',
        'new_ids':[5013,5014,5015],
        'reused_ids_changed_semantics':{'5002':'Stereo Delay Mix','5003':'Stereo Delay Enabled','5008':'Delay Time (seconds, old numeric range)','5009':'Delay Feedback (%)'},
        'host_state_migration':'Legacy chorus automation remains on same IDs but now controls stereo delay; explicit semantic change requested',
        'audio_renderer_qa':'pending; do not treat source integration as listening',
        'windows_binary_build':'pending',**preset}
    out=repo/a.report;out.write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    print('CP69: 192 source-compatible programs; 25 bounce plucks; stereo delay; orchestral physical targets')
if __name__=='__main__':main()
