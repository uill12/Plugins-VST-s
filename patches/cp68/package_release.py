#!/usr/bin/env python3
"""CP68 experimental binary provenance, preserve CP67/CP64 rollback."""
import argparse,json,pathlib
ap=argparse.ArgumentParser();ap.add_argument('directory',type=pathlib.Path);a=ap.parse_args()
root=a.directory;original=root/'CP65R1_PACKAGE_QA.json'
assert original.is_file(),'Native CLAP/VST3 strict binary metadata gate not completed'
data=json.loads(original.read_text(encoding='utf-8'))
assert data['version']=='1.0.68',data['version']
data.update({
 'checkpoint':'Albedo CP68 — warm Iridescent Systems led recombination (152 of 192 programs)',
 'release_status':'EXPERIMENTAL; keep CP67 verified Windows and CP64R1 user-confirmed stable as rollback',
 'presets_rebuilt':152,'reference_presets_unmodified':40,
 'authoritative_ref_priority':{'Iridescent Systems':.55,'Cellular':.18,'Subterranean Matter':.27},
 'sound_design_goal':'less strident, without forcing all sounds into the same dark harmonic profile',
 'native_sound_source':'original user CP67 C++ DSP with CP67 user-authorized deterministic substitute resources',
 'resource_bank_unchanged_from_cp67':True,
 'reported_actual_rendered_high_frequency_ratio_initial':.07798,
 'reported_actual_rendered_high_frequency_ratio_selected':.040418,
 'source_render_qa':'CP68_WARM_IRIDESCENT_QA.json + CP68_WARM_OUTLIER_QA.json',
 'studio_sound_quality_user_approved':False,
 'bitwig_asio4all_tested':False,
 'audition_notes':'CP68 C4 48k offline 0.7s signal only, not full instrument-register test',
 'stable_rollback':'CP64R1 user-confirmed; CP67 Windows CI verified',
})
(root/'CP68_EXPERIMENTAL_PACKAGE_QA.json').write_text(json.dumps(data,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
original.unlink()
print('CP68 experimental provenance recorded without promoting audio quality')
