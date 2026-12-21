import re,sys,json,collections
from pathlib import Path
n=sys.argv[1]
p=Path('runs')/n
e=p/'episode'
log=(e/'frontier_explorer.log').read_text()
goals=re.findall(r'dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=(\w+)',log)
terms=re.findall(r'dispatch_id=(\d+) NavigateToPose terminal_status=(\d+) goal_uuid=(\w+)',log)
assert goals and len(goals)==len(set(u for i,u in goals))==len(set(i for i,u in goals))
assert sorted(goals)==sorted((i,u) for i,s,u in terms) and all(s in '456' for i,s,u in terms)
print(n,len(goals),collections.Counter(s for i,s,u in terms))
o=json.loads((e/'nav_diagnostic/observer_status.json').read_text())
assert o['status']=='PASS' and not o['truncated'] and o['flush_complete'] and not o['costmap_truncated']
s=(e/'process_cleanup_summary.txt').read_text().splitlines()
assert all(i in s for i in ('application_stop=CONFIRMED','start_request_state=SENT_CONFIRMED','cleanup_control_session=CONFIRMED','cleanup_benchmark_process=CONFIRMED'))
assert 'absent_verified=true' in p.with_suffix('.cleanup.txt').read_text()
assert json.loads((e/'metrics/episode_metric_admission.json').read_text())['cleanup_validation']['process_cleanup_pass']
if n=='644003':
 assert len(goals)==80 and 'ENDPOINT_WAIT_EXHAUSTED rounds=43 reason=ENDPOINT_INPUT_INVALID' in log
 print(collections.Counter(re.findall('result=(\\w+)',log[log.index('dispatch_id=80 NavigateToPose goal accepted'):])))
