#!/usr/bin/env python3
"""CP69 experimental release provenance (requires native export and binary checks)."""
import argparse,json,pathlib
p=argparse.ArgumentParser();p.add_argument('directory',type=pathlib.Path);a=p.parse_args()
root=a.directory;old=root/'CP65R1_PACKAGE_QA.json'
assert old.is_file(),'Native CLAP and VST3 binary QA not completed'
x=json.loads(old.read_text(encoding='utf-8'))
assert x['version']=='1.0.69'
x.update({
 'checkpoint':'Albedo CP69 — tonal sculpting, orchestral physical targets, bounce, stereo delay',
 'release_status':'EXPERIMENTAL; preserve CP68 and user-confirmed CP64R1 as rollback',
 'engine':'CP67 verified C++ DSP + CP69 additive delay/bounce modifications',
 'programs':192,'pluck_bounce_programs':25,
 'new_host_parameter_ids':[5013,5014,5015],
 'reinterpreted_host_automation_ids':{
   '5002':'Stereo Delay Mix (was Chorus Mix)',
   '5003':'Stereo Delay Enabled (was Chorus Enabled)',
   '5008':'Delay Time seconds 0.02-6 (was Chorus Rate Hz)',
   '5009':'Delay Feedback % (was Chorus Spread %)'
 },
 'prior_project_sonic_direction':'baroque influence excluded',
 'artist_reference':'Max Cooper-like tonal evolution / microdetail / spectral movement; no artist recordings sampled',
 'acoustic_preference':'orchestral-inspired physical synthesis; no real orchestral sample library included',
 'legacy_preset_compatibility':'Host IDs maintained but chorus control semantics intentionally replaced; existing automation should be reviewed',
 'user_bitwig_asio4all_approval':False,
 'manual_hifi_approval':False,
 'stable_rollback':'CP64R1 user-confirmed; CP68 successful Windows CI'
})
(root/'CP69_EXPERIMENTAL_PACKAGE_QA.json').write_text(json.dumps(x,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
old.unlink()
print('CP69 experimental package audit provenance created')
