"""Verify observed failure signatures without granting episode admission."""
from pathlib import Path
import json,subprocess,sys,os
def read(p):return json.loads(p.read_bytes())
assert __debug__
for n in ['644003','644002']:
 p=Path('runs')/n
 e=p/'episode'
 j=n=='644002'
 r=read(e/'episode_request.json')
 assert r['algorithm_id']==('FULL_PLANCOST_DA_DIRECTION_V1' if j else 'ORIGINAL_MRTSP')
 assert r['configuration']['max_candidates']==(4 if j else 12)
 assert r['configuration']['planning_horizon']==(4 if j else 8)
 assert read(e/'gazebo_initial_entity_pose.json')['status']=='PASS'
 assert read(p.with_suffix('.runtime_environment_comparison.json'))['pass']
 assert read(e/'prestart_start_gate_audit.json')['gate_status']=='PASS'
 params=read(e/'prestart_parameter_readback.json')
 rows=[x for g in params['parameter_results'].values() for x in g]
 assert len(rows)==(88 if j else 44) and all(x['status']=='PASS' and x['actual_value']==x['expected_value'] for x in rows)
 assert not list(e.rglob('raw_costmap_pairs/*'))
 delta=(read(e/'environment_readiness_stable.json')['phase_started_ns']-read(e/'environment_readiness.json')['checked_ns'])/1e9
 assert delta>=3
 assert read(e/'gazebo_seed_check.json')['seed']==20264401
 assert (e/'metrics/full_map_artifacts/cleanup_final.int8.gz').stat().st_size>0
 assert 'remove_exit=0' in p.with_suffix('.cleanup.txt').read_text()
 assert p.with_suffix('.blocked').exists()
 assert read(e/'metrics/episode_metric_admission.json')['cleanup_validation']['process_cleanup_pass']==(not j)
 if j:
  assert any(x['name']=='full_plancost_episode_query_budget' and x['actual_value']==1200 for x in rows)
  assert 'SAFETY_BLOCKED_QUERY_CLEANUP_UNCONFIRMED' in (e/'frontier_explorer.log').read_text()
 print(n,'gap',delta,'params',len(rows),'HOLD')
print('failure evidence verified')
