#!/usr/bin/env python3
"""Update only semantically obsolete historical chorus test/metadata names.

Keep the existing CP60 DSP safety, modulation, FDN and click assertions active;
CP69's dedicated CTest covers real delay and bounce across sample rates.
"""
from __future__ import annotations
import argparse,pathlib

def main():
 p=argparse.ArgumentParser();p.add_argument('--repo',type=pathlib.Path,default=pathlib.Path('.'));a=p.parse_args()
 root=a.repo.resolve()
 rt=root/'Albedo-JUCE-Native/tests/cp60_fx_rt.cpp'
 s=rt.read_text(encoding='utf-8')
 assert s.count('fxChorusMix_')==3
 s=s.replace('fxChorusMix_','fxDelayMix_')
 s=s.replace('Chorus and diffusion must follow','Delay and diffusion must follow')
 rt.write_text(s,encoding='utf-8')
 dt=root/'Albedo-JUCE-Native/tests/cp60_dsp_quality.cpp'
 s=dt.read_text(encoding='utf-8')
 assert 'Chorus phase continuity' in s
 s=s.replace('phase-continuous chorus','click-safe delay time automation')
 s=s.replace('Chorus rate automation must not jump the delay phase','Delay time automation must crossfade taps without clicks')
 s=s.replace('Chorus phase continuity','Stereo delay time automation continuity')
 dt.write_text(s,encoding='utf-8')
 meta=root/'Albedo-JUCE-Native/tools/cp61_package_metadata.py'
 sm=meta.read_text(encoding='utf-8')
 needle='"space_mod_drives_chorus_reverb_diffusion":True'
 assert sm.count(needle)==1
 sm=sm.replace(needle,'"space_mod_drives_delay_reverb_diffusion":True')
 meta.write_text(sm,encoding='utf-8')
 cmake=root/'Albedo-JUCE-Native/CMakeLists.txt'
 old=cmake.read_text(encoding='utf-8')
 assert 'VERSION 1.0.69' in old and 'AlbedoCP69DelayBounce' not in old and 'AlbedoCP69IdleReentry' not in old
 new=old+'''
# CP69: real stereo-delay and underdamped-pluck regression across host rates.
if(BUILD_TESTING AND WIN32)
  add_executable(AlbedoCP69DelayBounce
    ../patches/cp69/tests/test_cp69_delay_bounce.cpp
    "${ALBEDO_DSP_ROOT}/src/vitriol_dsp.cpp")
  target_compile_features(AlbedoCP69DelayBounce PRIVATE cxx_std_20)
  target_include_directories(AlbedoCP69DelayBounce PRIVATE "${ALBEDO_DSP_ROOT}/include")
  add_test(NAME cp69_real_stereo_delay_and_pluck_bounce COMMAND AlbedoCP69DelayBounce)

  # CP69R1: DAW idle-to-first-note and 12-voice ownership across low ASIO blocks.
  add_executable(AlbedoCP69IdleReentry
    ../patches/cp69/tests/test_cp69_idle_reentry.cpp
    "${ALBEDO_DSP_ROOT}/src/vitriol_dsp.cpp")
  target_compile_features(AlbedoCP69IdleReentry PRIVATE cxx_std_20)
  target_include_directories(AlbedoCP69IdleReentry PRIVATE "${ALBEDO_DSP_ROOT}/include")
  add_test(NAME cp69_idle_reentry_and_polyphonic_note_ownership COMMAND AlbedoCP69IdleReentry)
endif()
'''
 cmake.write_text(new,encoding='utf-8')
 print('CP69 historical test contracts updated; delay/bounce and idle reentry CTests registered')
if __name__=='__main__':main()