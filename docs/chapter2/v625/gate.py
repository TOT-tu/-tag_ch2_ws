from pathlib import Path as P
import json,sys,hashlib,subprocess
n=sys.argv[1];p=P('runs/B0J_'+n);e=p/'episode'
def j(path):return json.loads(path.read_bytes())
def get(key):return j(e/(key+'.json'))
def head(repo):return subprocess.check_output(['git','-C',repo,'rev-parse','HEAD'],text=True).strip()
m=j(P('deploy/deployment_manifest.json'))
assert m['algorithm_source_sha']==head('source') and m['explorer_source_sha']==head('explorer')
for item in m['critical_artifacts']:
 path=item['path']
 assert path in get(item['process_role']+'_process_identity')['mapped_project_files']
 assert hashlib.sha256(P(path.replace('/validation/','deploy/')).read_bytes()).hexdigest()==item['sha256']
assert any(x.endswith('libfrontier_exploration_ros2_core.so') for x in get('explorer_process_identity')['mapped_project_files'])
a=get('prestart_start_gate_audit');r=get('prestart_parameter_readback')
assert a['readback_result_sha256']==hashlib.sha256((e/'prestart_parameter_readback.json').read_bytes()).hexdigest()
assert a['run_id'].endswith(n) and a['explorer_source_sha']==head('explorer') and r['all_required_parameters_verified']
if n=='87011':
 assert a['readback_completed_monotonic_ns']<a['start_authorized_monotonic_ns']<a['start_attempted_monotonic_ns']
else:assert a['start_attempted_monotonic_ns'] is None
v={key:{x['name']:x['actual_value'] for x in rows} for key,rows in r['parameter_results'].items()}
f=v['/frontier_explorer'];t=v['/tag_ch2_online_decision_node']
assert f['tag_ch2_selection_strategy']==t['tag_ch2_selection_strategy']=='FULL_PLANCOST_DA_DIRECTION_V1'
assert f['autostart'] is f['tag_ch2_legacy_decision_path_enabled'] is f['tag_ch2_baseline_fallback_enabled'] is False
assert t['episode_query_budget']==t['full_plancost_episode_query_budget']==450 and t['query_budget']==16 and t['full_plancost_max_decision_requests']==150
assert get('persistent_lifecycle_gate_summary')['phase_results']=={'INITIAL_WAIT':True,'FINAL_CONFIRMATION':True}
r,s=[get('environment_readiness'+suffix) for suffix in ('','_stable')]
assert s['checked_ns']-r['checked_ns']>=10**10
for w in (r,s):
 assert w['status']=='PASS' and all(w['transforms'].values()) and all(x==3 for x in w['lifecycle_states'].values())
 assert len(w['samples'])==5 and all(t['valid'] and 0<=w['clock_last_ns']-t['stamp']<=3000000000 and 0<=w['checked_ns']-t['received']<=3000000000 for t in w['samples'].values())
print(n,head('source'),head('explorer'),t['tag_ch2_selection_strategy'],t['full_plancost_episode_query_budget'],a['start_attempted_monotonic_ns'],(s['checked_ns']-r['checked_ns'])/1e9)
