#!/usr/bin/env python3
import json,pathlib,sys,hashlib
root=pathlib.Path(sys.argv[1])
old=root/'CP65R1_PACKAGE_QA.json'
x=json.loads(old.read_text(encoding='utf-8'))
assert x['version']=='1.0.75'
x.update({'checkpoint':'Albedo CP75','version':'1.0.75','build_date':'2026-12-04','gui_checkpoint':'CP75','release_status':'Windows CI candidate; in-DAW approval pending','stable_rollback':'CP69 user-confirmed stable','programs':192,'registered_parameters':235,'foundation_programs':191,'bounce_programs':84,'new_host_parameter_ids':[8301],'legacy_state_assignment_foundation_default':0,'space_mod_drives_delay_reverb_diffusion':True,'user_bitwig_asio4all_approval':False,'manual_hifi_approval':False})
for k in ('space_mod_drives_chorus_reverb_diffusion','rebalanced_concept_tree_programs','new_bank_display_label','sources','sound_impact_stage','one_ms_arp_off_onset_regression'):
    x.pop(k,None)
(root/'CP75_PACKAGE_QA.json').write_text(json.dumps(x,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
old.unlink()
print('CP75 candidate package provenance generated')
