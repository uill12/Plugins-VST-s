#!/usr/bin/env python3
"""Rebuild missing CP67 sound banks from original, deterministic, license-safe synthesis.

IMPORTANT: These are SUBSTITUTE banks, NOT byte-identical to the missing banks
in the user export. Exact format contracts are validated against CP67 DSP.
Original audio only, not the A/B MP3 previews. Writes a clear provenance JSON.
"""
from __future__ import annotations
import argparse, hashlib, json, math, struct, pathlib
import numpy as np

SAMPLE_RATE=96000
C4=261.6255653005986
FRAMES=215760
OSC_CYCLES=588
assert abs(SAMPLE_RATE*OSC_CYCLES/FRAMES-C4)<.004
N_MATERIALS=32
N_WAVE=24

def sha(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        for b in iter(lambda:f.read(1048576),b''):h.update(b)
    return h.hexdigest()

def spectral_profile(i: int, h: np.ndarray)->np.ndarray:
    root=i//4
    rng=np.random.default_rng(0xA16B0+i*881)
    if root==0:
        amp=1/h**(1.3+0.4*(i%4));amp[1:]*=0.22 if i==0 else .66
        if i%4==2: amp[1::2]*=.13
    elif root==1:
        amp=1/h**(.85+.15*(i%4));amp*=np.exp(-h/(14.+i))
        if i%2:amp[h%2==0]*=.4
    elif root==2:
        f=(350.+110*(i%4),900.+130*(i%4),2200.+190*(i%4))
        amp=sum(np.exp(-.5*((h*C4-x)/(x*.18))**2)*(.75**j) for j,x in enumerate(f))
        amp=amp*.8/h**.5+.07/h
    elif root==3:
        amp=.45/h**1.2+np.exp(-.5*((h-(5+(i%4)*2))/2.8)**2)
        amp*=np.exp(-h/40.)
    elif root==4:
        amp=.3/h**.85+sum(np.exp(-.5*((h-m)/(.6+.08*m))**2) for m in (3+i%4,9+i%3,17+i%2))
        amp*=np.exp(-h/33.)
    elif root==5:
        amp=(.15+np.abs(np.sin(h*.88+i)))/h**(.56+.2*(i%3));amp[::3]*=.25
        amp*=np.exp(-h/35.)
    elif root==6:
        amp=(.12+rng.random(len(h))*.6)/h**(.8+.1*(i%4));amp*=np.exp(-h/31.)
    else:
        amp=(.15+rng.random(len(h)))/h**.68; amp[:3]+=np.array([1.0,.4,.2])
        amp*=np.exp(-h/(12+3*(i%4)))
    return np.maximum(0.,amp)

def render_material(i:int,n:int=FRAMES)->np.ndarray:
    rng=np.random.default_rng(0x67C0DE+i)
    # Exactly 588 f0 cycles for 2.2475 seconds: safe periodic loop at ~C4.
    t=np.arange(n,dtype=np.float64)/n
    h=np.arange(1,43,dtype=np.float64)
    amp=spectral_profile(i,h)
    # Upper partials are removed before alias-prone high frequencies.
    amp[h*C4>11000]=0
    amp/=np.maximum(np.sum(amp),1e-10)
    phase=rng.uniform(-np.pi,np.pi,len(h))
    sig=np.zeros(n,np.float64)
    # A small number of physically motivated envelope dimensions varies across
    # the loop, with all modulators wrapping on integer cycles.
    mod=np.sin(2*np.pi*(1+(i%5))*t+phase[0]);
    for j,hz in enumerate(h):
        if amp[j]<1e-5:continue
        # Keep integer cycle counts for every partial; vibrato-free base pitch.
        c=int(hz)*OSC_CYCLES
        a=amp[j]*(1+(.04+.025*(i%4))*mod*np.sin(j*.23+.9))
        sig+=a*np.sin(2*np.pi*c*t+phase[j])
    if i>=28:
        # Cyclic colored noise with low RMS: texture, not permanent full-scale hiss.
        rr=rng.standard_normal(n)
        rfft=np.fft.rfft(rr)
        fq=np.fft.rfftfreq(n,1/SAMPLE_RATE)
        high=350+140*(i-28)
        shape=(fq/(fq+high))*np.exp(-fq/(3500+1200*(i-28)))
        rfft*=shape
        nse=np.fft.irfft(rfft,n=n)
        nse/=max(np.max(np.abs(nse)),1e-8)
        sig+=.10*nse
    sig-=np.mean(sig)
    # Soft body, enough headroom for 12-note chords; avoid pre-clipped file.
    target_rms=10**(-22./20)
    sig*=target_rms/max(np.sqrt(np.mean(sig*sig)),1e-8)
    peak=np.max(np.abs(sig))
    if peak>.35:sig*=.35/peak
    # Reconcile loop seam by in-phase circular crossfade within ~2.5ms.
    fade_n=240
    left=sig[:fade_n].copy();right=sig[-fade_n:].copy()
    # Correction only to edge offset with smooth fades; protects whole loop.
    delta=sig[-1]-sig[0]
    u=np.linspace(0,1,fade_n)
    sig[:fade_n]+=(delta*.5)*(1-u)**2
    sig[-fade_n:]-=(delta*.5)*u**2
    return np.clip(sig,-1.,1.)

def to_pcm24(x):
    ints=np.clip(np.rint(x*8388607),-8388608,8388607).astype('<i4')
    u=(ints.astype(np.uint32)&0xffffff)
    out=np.empty((len(u),3),dtype=np.uint8)
    out[:,0]=u&255;out[:,1]=(u>>8)&255;out[:,2]=(u>>16)&255
    return out.tobytes()

def materia_bank(path:pathlib.Path,meta:dict):
    # DSP requires exactly VTRB1\0\0\0 count=32, SR=96k, n=215760.
    with path.open('wb') as f:
        f.write(b'VTRB1\0\0\0'+struct.pack('<III',N_MATERIALS,SAMPLE_RATE,FRAMES))
        for i in range(N_MATERIALS):
            s=render_material(i)
            f.write(to_pcm24(s))
            if len(meta['materials'])>i:
                m=meta['materials'][i]
                m['substitute_generation']={'method':'original cyclic harmonic synthesis',
                    'target_rms_dbfs':-22,'applied_true_peak_limit':.35,
                    'seam_error_after':round(float(s[0]-s[-1]),7),
                    'actual_rms_dbfs':round(float(20*np.log10(max(1e-9,np.sqrt(np.mean(s*s))))),4)}
    assert path.stat().st_size==20+32*3*FRAMES

def build_waveedit(path:pathlib.Path):
    # ALBWT59 : 24 x 8 mip levels x 64 frames x 256 PCM16 cycles,
    # followed by 24 x 12,288 PCM16 grain samples (48 cycles).
    n=256
    rng=np.random.default_rng(0x670000)
    with path.open('wb') as f:
        f.write(b'ALBWT59\0'+struct.pack('<IIIII',N_WAVE,64,n,8,12288))
        # Write exact disk order expected by waveEditSample() and grain reader.
        for bank in range(N_WAVE):
            h=np.arange(1,129,dtype=np.float64)
            amp=spectral_profile((bank*7)%32,h)
            amp/=max(np.sum(amp),1e-9)
            phase=rng.uniform(-2*np.pi,2*np.pi,len(h))
            base=np.zeros((64,256),dtype=np.float64)
            tt=np.arange(256)/256.
            for frame in range(64):
                drift=frame/63.
                wave=np.zeros(256)
                for k in range(1,129):
                    mod=(.80+.20*np.cos((frame/63.)*2*np.pi*(1+bank%5)+k*.26))
                    if amp[k-1]<1e-5:continue
                    wave+=amp[k-1]*mod*np.sin(2*np.pi*k*tt+phase[k-1]+drift*.3*(bank%7))
                wave-=wave.mean()
                base[frame]=wave
            peak=np.max(np.abs(base));base*=.66/max(peak,1e-8)
            for mip in range(8):
                # Hard FFT band-limits match DSP mip selection; no data-dependent filter.
                limit=max(1,128>>mip)
                spec=np.fft.rfft(base,axis=1)
                spec[:,limit+1:]=0
                band=np.fft.irfft(spec,n=n,axis=1)
                f.write(np.clip(np.rint(band*32767),-32768,32767).astype('<i2').tobytes())
        for bank in range(N_WAVE):
            # 48-cycle original texture with cross-frame movement and integer loops.
            grain=np.empty(12288,np.float64)
            for k in range(48):
                t=np.arange(256)/256.
                h=np.arange(1,34,dtype=np.float64)
                amp=spectral_profile((bank*7)%32,h)
                amp/=max(np.sum(amp),1e-9)
                raw=sum(amp[j-1]*np.sin(2*np.pi*j*t+(k/48)*.7*j/(j+6)) for j in range(1,34))
                grain[k*256:(k+1)*256]=raw
            grain-=grain.mean();grain*=.53/max(np.max(np.abs(grain)),1e-8)
            f.write(np.clip(np.rint(grain*32767),-32768,32767).astype('<i2').tobytes())
    assert path.stat().st_size==28+2*(N_WAVE*8*64*256+N_WAVE*12288)

def main():
    p=argparse.ArgumentParser();p.add_argument('--project',type=pathlib.Path,required=True)
    args=p.parse_args();root=args.project;target=root/'resources';target.mkdir(parents=True,exist_ok=True)
    metadata=json.loads((root/'materia_concept_tree_cp67.json').read_text())
    pcm=target/'cp67_materia_SUBSTITUTE.vtrb';wav=target/'cp67_waveedit_SUBSTITUTE.albw'
    materia_bank(pcm,metadata);build_waveedit(wav)
    result={'checkpoint':'CP67 with user-authorized sound substitution',
      'source':'original procedural synthesis from material concept tree, not missing CP67 original audio',
      'license':'original generated material',
      'old_declared_hashes_not_matched':True,
      'files':[{ 'file':p.name,'size':p.stat().st_size,'sha256':sha(p)} for p in [pcm,wav]],
      'methods':['periodic harmonic generation','resonant spectra','formants','intentional colored stochastic texture',
         'FFT-banded mipmaps','48-cycle grain tables'],
      'original_missing_pcm_expected_sha256':metadata.get('resource_sha256'),
      'presets':'unchanged CP67 export; actual listening/render QA must be re-run on substituted banks'
    }
    (target/'CP67_SUBSTITUTION_MANIFEST.json').write_text(json.dumps(result,indent=2)+'\n')
    (target/'CP67_SUBSTITUTION_SHA256SUMS.txt').write_text(''.join(x['sha256']+'  '+x['file']+'\n' for x in result['files']))
    print(json.dumps(result,indent=2))
if __name__=='__main__':main()
