from pathlib import Path
import re,json,hashlib
assert __debug__
p=Path('runs/B1J_87032')
e=p/'episode'
def read(p):return json.loads(p.read_bytes())
def get(k):return read(e/(k+'.json'))
assert get('persistent_lifecycle_gate_summary')['mode']=='persistent'
assert [x['kind'] for x in get('runtime_stop_timeline')['events']]==['SESSION_STARTED']
assert not any((e/f).exists() for f in ['explorer_start.log','explorer_launch_identity.json','tag_ch2_launch_identity.json','nav_diagnostic','prestart_start_gate_audit.json'])
summary=(e/'process_cleanup_summary.txt').read_text().splitlines()
for line in ['cleanup_benchmark_process=CLEANUP_UNCONFIRMED','start_request_state=NOT_SENT','cleanup_control_session=CONFIRMED','RUNTIME_GUARD_FAILED: bounded termination failed']:
 assert line in summary
for row in list(map(json.loads,Path('B1J.live').read_text().splitlines()))[1:]:
 snap=read(e/row['file'])
 assert all(snap[k]==row[k] for k in row if k!='file')
 assert snap['pid']==snap['pgid']==snap['sid']
log=(e/'benchmark.log').read_text()
opened={int(i):k for k,i in re.findall(r'\[INFO\] \[([^]]+)\]: process started with pid \[(\d+)\]',log)}
finished={int(i) for i in re.findall(r'process has finished cleanly \[pid (\d+)\]',log)}
print('opened',len(opened),'clean finish records',len(finished),'no clean finish record',[(i,opened[i]) for i in opened.keys()-finished])
assert read(p.with_suffix('.identity.json'))['entry']['run_id']==87032
state,=read(p.with_suffix('.container_state.json'))
assert state['State']['Status']=='exited' and state['Id']==p.with_suffix('.container_remove.log').read_text().strip()
assert 'absent_verified=true' in p.with_suffix('.cleanup.txt').read_text()
assert state['Id'] not in p.with_suffix('.after_remove.txt').read_text()
for d in (e,p):
 files=read(d/'critical_evidence_index.json')['files']
 for key,meta in files.items():
  if 'sha256' in meta:assert hashlib.sha256((d/key).read_bytes()).hexdigest()==meta['sha256']
 print('hashed',d,sum('sha256' in m for m in files.values()))
print('HOLD: no Start, group cleanup unconfirmed, container absent')
