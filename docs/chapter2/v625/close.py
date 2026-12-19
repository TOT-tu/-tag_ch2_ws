from pathlib import Path as P
import json,csv,collections,re,hashlib
p=P('runs/B0J_87011');e=p/'episode';m=e/'metrics'
def j(x):return json.loads(x.read_bytes())
for d in (p,e):
 for k,v in j(d/'critical_evidence_index.json')['files'].items():
  if v.get('sha256'):assert hashlib.sha256((d/k).read_bytes()).hexdigest()==v['sha256'],k
print('indices ok')
s=(e/'process_cleanup_summary.txt').read_text()
assert 'UNCONFIRMED' not in s and all(x in s for x in ['application_stop=CONFIRMED','start_request_state=SENT_CONFIRMED','oracle_cleanup=CONFIRMED','nav_stall_observer_flush=CONFIRMED'])
assert j(e/'explorer_start.log')['response']['accepted'] and j(e/'cleanup_stop.log')['ok']
assert j(e/'oracle_cleanup_status.json')['status']=='ORACLE_IDLE_CONFIRMED'
o=j(e/'nav_diagnostic/observer_shutdown.json')
assert o['flush_complete'] and not o['truncated'] and o['shutdown_observed']
assert p.with_suffix('.cleanup.txt').read_text().strip()=='run_exit=0 remove_exit=0 absent_exit=1'
l=(e/'frontier_explorer.log').read_text()
goals=re.findall(r'dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=(\w+)',l)
ends=re.findall(r'NavigateToPose terminal_status=(\d+) goal_uuid=(\w+)',l)
assert goals and len(set(u for i,u in goals))==len(goals)==len(ends) and {u for i,u in goals}=={u for i,u in ends}
assert all(i in ('4','5','6') for i,u in ends)
print('closed',len(goals),collections.Counter(i for i,u in ends))
a=j(m/'episode_metric_admission.json');v=j(m/'episode_interval_metrics.json')
print(a['episode_final_admission'],v['measurement_status'],{k:round(x,4) for k,x in v.items() if k.endswith(('_time_s','_distance_m')) and x is not None})
assert 'exploration_termination=FRONTIER_EXHAUSTED' in s and a['episode_final_admission']=='PASS' and a['analyzer_return_success'] and a['collector_return_goal_uuid']==a['analyzer_return_goal_uuid']==goals[-1][1]
assert v['return_terminal_status']==4 and v['measurement_status']=='PASS'
for x in j(p.with_suffix('.coverage_evaluation.json'))['snapshots']:
 if x['name'] in ('exploration_end','return_succeeded'):
  k=x['roi_known_free_cells']+x['roi_known_occupied_cells']
  print(x['name'],k,x['roi_cells'],x['indoor_map_coverage_percent'])
  assert abs(100*k/x['roi_cells']-x['indoor_map_coverage_percent'])<1e-8
