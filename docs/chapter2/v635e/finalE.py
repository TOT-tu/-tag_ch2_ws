from scripts.e2.v635_batch import *
import re
before=read(Path("registry_before_E.json"))['reservations']
now=read(Path('../TAG_CH2_RUN_ID_REGISTRY.json'))['reservations']
assert now[:len(before)]==before
assert [a['run_id'] for a in now[len(before):]]==[635061,635016,635017,635018,635019,635020]
assert now[len(before)]['recovery_of']==635015
assert not any(a['run_id']==635021 for a in now)
print(json.dumps(dict(id=635015,slot=15,start='NOT_SENT',status='HOLD_PRESTART',replaced_by=635061)))
for i in [61,16,17,18,19,20]:
 r=row_for(i)
 p=Path(r['evidence_path'])
 e=p/'episode'
 m=read(e/'metrics/episode_interval_metrics.json')
 log=(e/'frontier_explorer.log').read_text()
 goals=re.findall(r'dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=(\w+)',log)
 terms=re.findall(r'dispatch_id=(\d+) NavigateToPose terminal_status=(\d+) goal_uuid=(\w+)',log)
 assert sorted(goals)==sorted((k,u) for k,s,u in terms) and terms[-1][1]=='4'
 assert log.count('Return-to-start goal accepted')==1
 events=list(map(json.loads,(e/'metrics/episode_boundary_events.jsonl').read_text().splitlines()))
 assert [x['event'] for x in events]==['EXPLORATION_STARTED','FRONTIER_EXHAUSTED','RETURN_SUCCEEDED']
 assert events[-1]['goal_uuid']==terms[-1][2]
 d=evaluate_episode(e,scene=r['scene_id'],start=r['start_name'])
 assert d==read(p.with_suffix('.coverage_evaluation.json'))
 cover,=[x['indoor_map_coverage_percent'] for x in d['snapshots'] if x['name']=='exploration_end']
 assert d['formal_coverage_qualification']=='FIXED_ROI_METRIC_QUALIFIED'
 assert read(e/'gazebo_seed_check.json')['seed']==r['seed']
 assert 'absent_verified=true' in p.with_suffix('.cleanup.txt').read_text()
 assert 'start_request_state=SENT_CONFIRMED' in (e/'process_cleanup_summary.txt').read_text()
 rc=Path(str(r['formal_run_id'])+'.v635a.json')
 result=dict(id=r['formal_run_id'],slot=r.get('original_plan_index',i),method=r['method'],block=r['block_id'],seed=r['seed'])
 if i in (61,18):
  assert rc.stat().st_size==0
  result.update(episode_status='SUCCESS',raw='FAIL',shutdown='WARN_TRACKER_CONTEXT_AND_SLAM_MINUS6' if i==61 else 'WARN_BRIDGE_MINUS11_THIS_RUN_ONLY',authority='user individual approval')
  if i==61:result['recovery_of']=635015
 else:
  receipt=read(rc)
  assert receipt['episode_status']=='SUCCESS'
  result.update(episode_status=receipt['episode_status'],shutdown=receipt['shutdown'])
 result.update(explore_s=m['explore_time_s'],return_s=m['return_time_s'],nav_terminal_count=len(terms),nav_aborted_count=sum(s=='6' for k,s,u in terms),coverage=cover,original=d['formal_coverage_qualification'],accepted=d['landmarks']['accepted'],supplemental=grade(d['landmarks']))
 print(json.dumps(result))
