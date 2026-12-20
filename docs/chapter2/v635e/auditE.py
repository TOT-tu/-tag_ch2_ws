from scripts.e2.v635_batch import *
import re, hashlib
if not __debug__:raise RuntimeError()
r=row_for(61)
p=Path(r['evidence_path'])
e=p/'episode'
parent=Path(row_for(15)['evidence_path'])
before=read(Path('registry_before_E.json'))['reservations']
now=read(Path('../TAG_CH2_RUN_ID_REGISTRY.json'))['reservations']
assert now[:len(before)]==before
for n,path in [(635015,parent),(635061,p)]:
    assert [x for x in now if x['run_id']==n]==[read(path.with_suffix('.identity.json'))['entry']]
assert [x['run_id'] for x in now if x.get('plan_key')==r['plan_key']]==[635015,635061]
assert 'start_request_state=NOT_SENT' in (parent/'episode/process_cleanup_summary.txt').read_text()
assert 'start_request_state=SENT_CONFIRMED' in (e/'process_cleanup_summary.txt').read_text()
assert len([x for x in (e/'metrics/episode_boundary_events.jsonl').read_text().splitlines() if json.loads(x)['event']=='EXPLORATION_STARTED'])==1
for script,arg in [('formal','61'),('check',p.name),('trace',p.name),('snapshots',p),('reason',p)]:
    sp.run([sys.executable,'-B',TOOLS/(script+'.py'),arg],check=True)
sp.run([sys.executable,'-B',DEP/'source/scripts/e1/readiness_responses.py',e],check=True)
trace=list(map(json.loads,(e/'process_cleanup_trace.jsonl').read_text().splitlines()))
b=[x for x in trace if x['identity_file']=='benchmark_process_identity.json']
sig,=[x for x in b if x['event']=='BRIDGE_SIGINT']
end,=[x for x in b if x['event']=='BRIDGE_EXITED']
group,=[x for x in b if x['event']=='AFTER']
assert group['action']=='SIGINT' and group['result']=='SENT' and group['monotonic_ns']>end['monotonic_ns']
log=(e/'benchmark.log').read_text().splitlines()
pid,=map(int,re.findall(r'frontier_path_tracker.py started \(pid=(\d+)\)', '\n'.join(log)))
assert any(m['pid']==pid and m['state']=='S' for m in group['members'])
z,=[i for i,l in enumerate(log) if 'parameter_bridge-' in l and 'finished cleanly' in l]
t,=[i for i,l in enumerate(log) if 'Traceback' in l]
fault,=[i for i,l in enumerate(log) if 'RCLError: failed to initialize wait set: the given context is not valid' in l]
assert z<t<fault and 'frontier_path_tracker.py' in log[t+1] and any('rclpy.spin(node)' in l for l in log[t:fault])
assert b[-1]['event']=='EMPTY' and not b[-1]['members']
assert all(l.startswith(' ') or l.startswith('[') for l in log[t+1:fault])
print('tracker',pid,'lines',t+1,fault+1,'group SIGINT then EMPTY')
saved=read(Path(p.name+'.flush.json'))
assert len(saved)==18
for f,(ns,h) in saved.items():
    assert Path(f).stat().st_mtime_ns==ns<sig['wall_ns'] and hashlib.sha256(Path(f).read_bytes()).hexdigest()==h
print('files',len(saved),'margin_ms',(sig['wall_ns']-max(x[0] for x in saved.values()))/1e6)
d=evaluate_episode(e,scene=r['scene_id'],start=r['start_name'])
assert d==read(p.with_suffix('.coverage_evaluation.json'))
print('replay',classify(int(Path(p.name+'.rc').read_text()),'',d))
