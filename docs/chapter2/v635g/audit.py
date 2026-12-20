from scripts.e2.v635_batch import *
reg=read(Path.home()/'TAG_CH2_RUN_ID_REGISTRY.json')['reservations']
from scripts.c4.check_and_reserve_run_identity import prestart_evidence
old=read(WORK/'registry_before_G.json')['reservations']
assert reg[:len(old)]==old
parent=row_for(25)
assert prestart_evidence(parent,Path(parent['evidence_path'])) in old
import re
r=row_for(62)
p=Path(r['evidence_path'])
e=p/'episode'
assert reg[len(old):]==[read(p.with_suffix('.identity.json'))['entry']]
assert not any(635026<=x['run_id']<=635030 for x in reg)
assert reg[-1]['recovery_of']==635025 and reg[-1]['plan_key']==parent['plan_key']==r['plan_key']
assert r['seed']==20263405 and r['method']=='J'
# Replay formal identity, Gazebo PID, parameter and goal UUID checks up to the success-only condition.
source=(TOOLS/'formal.py').read_text().split('assert {i for i,s,u in terms')[0]
assert source.endswith('==len(goals)\n')
ctx={'__file__':str(TOOLS/'formal.py')}
sys.argv=[ctx['__file__'],'62']
exec(source,ctx)
assert len(ctx['terms'])==26 and all(s=='5' for i,s,u in ctx['terms'])
assert set(ctx['cancel'])=={i for i,u in ctx['goals']}
log=ctx['log']
assert log.count('cancel_reason=FULL_NAVIGATION_NO_PROGRESS')==14
assert re.findall(r'CONTROL_STATE .*?"state":"(.*?)"',log)==['idle','running','stopping','idle']
assert [json.loads(l)['event'] for l in (e/'metrics/episode_boundary_events.jsonl').read_text().splitlines()]==['EXPLORATION_STARTED']
s=(e/'process_cleanup_summary.txt').read_text().splitlines()
assert {'application_stop=CONFIRMED','start_request_state=SENT_CONFIRMED','exploration_termination=TIME_LIMIT_REACHED','exploration_complete=false','oracle_cleanup=CONFIRMED'} <= set(s)
o=read(e/'oracle_cleanup_status.json')
assert o['status']=='ORACLE_IDLE_CONFIRMED' and o['active_decision'] is False
last={}
for l in (e/'process_cleanup_trace.jsonl').read_text().splitlines():
    t=json.loads(l)
    last[t['identity_file']]=t
assert len(last)==8 and all(t['event']=='EMPTY' and all(m['state']=='Z' for m in t['members']) for t in last.values())
assert 'absent_verified=true' in p.with_suffix('.cleanup.txt').read_text()
for name in ('status','shutdown'):
    a=read(e/f'nav_diagnostic/observer_{name}.json')
    assert a['truncated'] is False and a['flush_complete'] is True
    if name=='status':
        assert a['status']=='PASS' and a['costmap_truncated'] is False and a['dropped_count']==0
m=read(e/'metrics/episode_interval_metrics.json')
assert m['return_goal_uuid'] is None and m['measurement_status']=='NOT_MEASURED'
assert read(e/'metrics/full_map_artifacts/artifact_manifest.json')['missing_snapshots']==['exploration_end','return_succeeded']
assert read(p.with_suffix('.coverage_evaluation.json'))['status']=='EVALUATION_FAILED'
assert (WORK/'635062.v635a.json').stat().st_size==0
record=dict(id=635062,recovery_of=635025,method=r['method'],seed=r['seed'],start='SENT_CONFIRMED',episode_status='TIME_LIMIT_REACHED',success=False,return_sent=False,nav_terminal_count=26,canceled=26,no_progress=14,coverage=None,observer='PASS',cleanup='CONFIRMED',batch='HOLD')
Path(__file__).with_name('ledger.jsonl').write_text(json.dumps(record)+'\n')
print(record)
# Failure-only diagnostic. No formal registration or end-of-exploration substitution.
from scripts.e2 import tag_ch2_simple_map_coverage_evaluator as ev
root=e/'metrics/full_map_artifacts'
manifest=read(root/'artifact_manifest.json')
pose=read(e/'gazebo_initial_entity_pose.json')
assert pose['status']=='PASS'
_,tr,detail=ev.start_transform(pose,read(root/manifest['tf_file']))
roi,points=ev.engineering_reference(e,r['scene_id'],r['start_name'],manifest,pose)
entry,=[x for x in manifest['files'] if x['name']=='terminal_failure_last_valid']
meta,grid,raw,compressed=ev.load_snapshot(root,entry)
values=ev.evaluate_snapshot(meta,grid,roi,points,(float(detail['world_to_map_yaw_rad']),*tr.tolist()))
print('DIAGNOSTIC_ONLY',entry['name'],raw,values['indoor_map_coverage_percent'])
