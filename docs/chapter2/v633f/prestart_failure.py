from pathlib import Path
import json,sys,hashlib,collections
assert __debug__
p=Path(sys.argv[1]);e=p/'episode'
def load(f):return json.loads(f.read_bytes())
def read(key):return load(e/(key+'.json'))
gate=read('persistent_lifecycle_gate_summary')
records=list(map(json.loads,(e/'persistent_lifecycle_gate.jsonl').read_text().splitlines()))
states=collections.Counter(tuple((n,r.get('state_label')) for n,r in sorted(x['responses'].items())) for x in records)
print(gate['status'],len(records),states)
assert records and not any(r['passed'] for r in records)
assert 'failed to send response to /smoother_server/change_state (timeout)' in (e/'benchmark.log').read_text()
assert [r['kind'] for r in read('runtime_stop_timeline')['events']]==['SESSION_STARTED']
assert not any((e/f).exists() for f in ('explorer_start.log','tag_ch2_online.log','frontier_explorer.log','prestart_start_gate_audit.json','nav_diagnostic','explorer_launch_identity.json'))
assert 'start_request_state=NOT_SENT' in (e/'process_cleanup_summary.txt').read_text()
for role in ('control_session','benchmark_process'):
 assert 'cleanup_'+role+'=CONFIRMED' in (e/'process_cleanup_summary.txt').read_text()
 saved=read(role+'_identity')
 assert saved['pid']==saved['pgid']==saved['sid']>1
assert p.with_suffix('.blocked').is_file()
state,=load(p.with_suffix('.container_state.json'))
assert state['State']['Status']=='exited' and state['Id']==p.with_suffix('.container_remove.log').read_text().strip()
assert 'absent_verified=true' in p.with_suffix('.cleanup.txt').read_text()
assert state['Id'] not in p.with_suffix('.after_remove.txt').read_text()
assert load(p.with_suffix('.identity.json'))['entry']['run_id']==int(p.name.split('_')[-1])
for d in (e,p):
 for key,meta in load(d/'critical_evidence_index.json')['files'].items():
  if 'sha256' in meta:assert hashlib.sha256((d/key).read_bytes()).hexdigest()==meta['sha256']
print('NO START, Explorer and Oracle not launched, both created groups closed, container absent')
