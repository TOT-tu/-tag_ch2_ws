"""635018 only. Inspect exited bridge without changing production script or receipt."""
from scripts.e2.v635_batch import *
import hashlib
if not __debug__:raise RuntimeError()
r=row_for(18)
p=Path(r['evidence_path'])
e=p/'episode'
for script,arg in [('formal','18'),('check',p.name),('trace',p.name),('snapshots',p),('reason',p)]:
    sp.run([sys.executable,'-B',TOOLS/(script+'.py'),arg],check=True)
sp.run([sys.executable,'-B',DEP/'source/scripts/e1/readiness_responses.py',e],check=True)
assert read(p.with_suffix('.runtime_environment_comparison.json'))['pass']
assert 'absent_verified=true' in p.with_suffix('.cleanup.txt').read_text()
assert int(Path('C1-R1_P.rc').read_text())==int(Path('C1-R1_P.watchrc').read_text())==0
b=[x for x in map(json.loads,(e/'process_cleanup_trace.jsonl').read_text().splitlines()) if x['identity_file']=='benchmark_process_identity.json']
sig,=[x for x in b if x['event']=='BRIDGE_SIGINT']
end,=[x for x in b if x['event']=='BRIDGE_EXITED']
group,=[x for x in b if x['event']=='AFTER']
assert sig['target']==end['target']==263
assert group['action']=='SIGINT' and group['result']=='SENT' and group['monotonic_ns']>end['monotonic_ns']>sig['sent_ns']
assert any(m['pid']==263 and m['start_ticks']==sig['start_ticks'] for m in sig['members'])
assert not any(m['pid']==263 for m in end['members'])
log=(e/'benchmark.log').read_text().splitlines()
deaths=[i for i,l in enumerate(log) if 'process has died' in l]
assert deaths==[534] and 'signal_handler(' in log[533] and 'parameter_bridge-3' in log[533]
assert 'parameter_bridge-3' in log[534] and 'pid 263, exit code -11,' in log[534]
assert b[-1]['event']=='EMPTY' and not b[-1]['members']
saved=read(Path(p.name+'.flush.json'))
assert len(saved)==18
for f,(ns,h) in saved.items():
    assert Path(f).stat().st_mtime_ns==ns<sig['wall_ns'] and hashlib.sha256(Path(f).read_bytes()).hexdigest()==h
print('raw EXIT FAIL -11, files',len(saved),'margin_ms',(sig['wall_ns']-max(x[0] for x in saved.values()))/1e6)
d=evaluate_episode(e,scene=r['scene_id'],start=r['start_name'])
assert d==read(p.with_suffix('.coverage_evaluation.json'))
print('replay',classify(0,'',d))
