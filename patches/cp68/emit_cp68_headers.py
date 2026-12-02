#!/usr/bin/env python3
"""Emit exact 64-program JUCE factory headers from final CP68 data.

Output header follows existing CP67 Change/Preset ABI and stable 192 slot IDs.
"""
import json,pathlib,argparse
BANKS=[('material_factory_bank.json','AlbedoMaterialBank.hpp','albedo_material'),('recursive_forms_bank.json','AlbedoCreativeBank.hpp','albedo_creative'),('morph_expansion_bank.json','AlbedoMorphBank.hpp','albedo_morph')]
def cppq(s):return json.dumps(s,ensure_ascii=False)
def main():
 p=argparse.ArgumentParser();p.add_argument('--root',required=True,type=pathlib.Path);a=p.parse_args();root=a.root
 source=root/'Albedo-JUCE-Native/Metadata';dest=root/'Albedo-JUCE-Native/Source';dest.mkdir(parents=True,exist_ok=True)
 for name,target,namespace in BANKS:
  rows=json.loads((source/name).read_text(encoding='utf-8'))
  assert len(rows)==64 and [r['index'] for r in rows]==list(range(rows[0]['index'],rows[0]['index']+64))
  chunks=['#pragma once','// CP68 regenerated with actual CP67 DSP rendered-audio selection; CP67 host IDs retained.',
   '#include <array>','#include <cstddef>','#include <cstdint>',f'namespace {namespace} {{',
   'struct Change { uint32_t id; float value; };',
   'struct Preset { int index; const char* name; const char* family;',
   ' const char* role; int baseIndex; const Change* changes; std::size_t changeCount; };']
  for r in rows:
   i=r['index'];chunks.append(f'inline constexpr Change changes_{i}[] = {{')
   for key,val in r['overrides'].items():
    value=float(val);fmt=format(value,'.9g')
    if 'e' not in fmt and '.' not in fmt:fmt+='.0'
    if fmt in ('inf','nan','-inf'):raise RuntimeError('nonfinite')
    chunks.append(' {'+str(int(key))+'u, '+fmt+'f},')
   chunks.append('};')
  chunks.append('inline constexpr std::array<Preset,64> patches{{')
  for r in rows:
   i=r['index']; chunks.append(' {'+', '.join((str(i),cppq(r['name']),cppq(r['family']),cppq(r['role']),str(int(r['baseIndex'])),f'changes_{i}',f'std::size(changes_{i})'))+'},')
  chunks.extend(['}};','static_assert(patches.size()==64);',f'}} // namespace {namespace}',''])
  out=dest/target;out.write_text('\n'.join(chunks),encoding='utf-8')
  print(out, out.stat().st_size)
if __name__=='__main__':main()
