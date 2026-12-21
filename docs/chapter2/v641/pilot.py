"""One V6.41 pilot or read-only recheck. Run from ~/TAG_CH2_V641."""
import json, os, re, subprocess as sp, sys
from pathlib import Path
from scripts.e2.v641_pilot import REFERENCES, MODE
from scripts.e2.formal_slot import row_for
from scripts.e2.multistart_contract import canonical_sha256
from scripts.e2.v635.outcome import loss
from scripts.e2.tag_ch2_simple_map_coverage_evaluator import evaluate_episode

assert __debug__ and Path.cwd()==Path.home()/'TAG_CH2_V641'
W=Path.cwd()
tools=W/'source/scripts/e2/v635'
def read(path):
    return json.loads(path.read_bytes())

def run(n):
    r=row_for(REFERENCES[n])
    assert r['method']=='J' and not list((W/'runs').glob(str(n)+'*'))
    assert not any(str(x['run_id'])==str(n) for x in read(W.parent/'TAG_CH2_RUN_ID_REGISTRY.json')['reservations'])
    assert not (W/str(n)).with_suffix('.log').exists()
    runner = W/'../tag_ch2_ws/scripts/e2/v635/one.sh' if n==641006 else tools/'one.sh'
    cmd=['bash',str(runner),str(n),str(n),'--real-execution-authorized',
         '--v641-pilot','--engineering-pilot','--seed',str(r['seed']),'--deployment',str(W/'deploy'),
         '--run-id',str(n),'--repetition',str(r['repetition']),'--scene',r['scene_id'],
         '--start',r['start_alias'],'--evidence',str(W/'runs'/str(n)),
         '--algorithm','full_plancost_da_direction']
    print(json.dumps(cmd),flush=True)
    sp.run(cmd,check=True)

def audit(n):
    r=row_for(REFERENCES[n]); name=str(n); p=Path('runs')/name; e=p/'episode'
    assert int(Path(name+'.watchrc').read_text())==0 and read(p.with_suffix('.runtime_environment_comparison.json'))['pass']
    assert json.loads(Path(name+'.live').read_text().splitlines()[0])['actual']=='rmw_fastrtps_cpp'
    assert 'absent_verified=true' in p.with_suffix('.cleanup.txt').read_text()
    q=read(e/'episode_request.json')
    assert q['engineering_pilot'] and q['formal_episode_admission']=='NOT_ADMITTED' and 'formal_slot' not in q
    assert q['plan_key']==canonical_sha256(['V641_RECOVERY_641002' if n==641006 else 'V641_PILOT',r['plan_key']])
    assert q['algorithm_id']==MODE and q['episode_id'].startswith('CH2_V641_PILOT_') and q['episode_id'].endswith('_'+name)
    assert all(q[k]==r[k] for k in ['repetition','scene_id','start_alias','start_name'])
    assert q['seed_recorded']==r['seed']
    env=dict(os.environ,TAG_CH2_V641_REFERENCE=str(REFERENCES[n]))
    seed=json.loads(sp.check_output([sys.executable,'-B','-m','scripts.e2.formal_seed',str(REFERENCES[n]),e],env=env))
    assert seed==read(e/'gazebo_seed_check.json') and seed['seed']==r['seed']
    assert read(e/'gazebo_seed.json')['episode_id']==q['episode_id']
    sp.run([sys.executable,'-B',W/'source/scripts/e1/readiness_responses.py',e],check=True)
    pars=read(e/'prestart_parameter_readback.json')
    assert pars['parameter_spec_count']==88 and pars['run_id']==q['episode_id']
    for group in pars['parameter_results'].values():
        assert len({x['name'] for x in group})==len(group)
        assert all(x['status']=='PASS' and x['actual_value']==x['expected_value'] and
                   x['actual_type']==x['expected_type'] for x in group)
    log=(e/'frontier_explorer.log').read_text()
    goals=re.findall(r'dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=(\w+)',log)
    terms=re.findall(r'dispatch_id=(\d+) NavigateToPose terminal_status=(\d+) goal_uuid=(\w+)',log)
    assert goals and len(goals)==len(set(u for i,u in goals))==len(set(i for i,u in goals))
    assert sorted(goals)==sorted((i,u) for i,s,u in terms) and all(s in '456' for i,s,u in terms)
    events=[json.loads(l) for l in (e/'metrics/episode_boundary_events.jsonl').read_text().splitlines()]
    failure=loss(e,events,terms,log,q['episode_id'])
    cancellations=re.findall(r'PREEMPTION_CANCEL_ACCEPTED dispatch_id=(\d+)',log)
    assert len(cancellations)==len(set(cancellations))
    assert {i for i,s,u in terms if s=='5'}<=set(cancellations)<={i for i,u in goals}
    count=sum(s=='6' for i,s,u in terms)
    for script,args in [('check',[name]),('trace',[name]),('reason',[p]),('snapshots',[p]),('bridge',[p,'--recovered',str(count)])]:
        if failure and script in ('check','reason','snapshots'):args.append(failure)
        if script=='bridge' and not Path(name+'.flush.json').exists():args.append('--capture')
        sp.run([sys.executable,'-B',(W/'../tag_ch2_ws/scripts/e2/v635' if n==641006 else tools)/(script+'.py'),*args],check=True)
    rc=int(Path(name+'.rc').read_text())
    if not failure:
        assert rc==0 and not p.with_suffix('.blocked').exists()
        assert terms[-1]==(str(events[-1]['dispatch_id']),'4',events[-1]['goal_uuid'])
        assert log.count('Return-to-start goal accepted')==1 and all(x['episode_id']==q['episode_id'] for x in events)
        met=read(e/'metrics/episode_interval_metrics.json')
        assert met['measurement_status']=='PASS' and met['episode_id']==q['episode_id']
        assert evaluate_episode(e,scene=r['scene_id'],start=r['start_name'])==read(p.with_suffix('.coverage_evaluation.json'))
    else:
        assert rc==2 and p.with_suffix('.blocked').exists()
    traces=[read(f) for f in e.glob('decision_*_traces.json')]
    assert traces and sum(d['submitted_q'] for d in traces)<=450
    assert all(not d['submission_uncertain_query_count'] for d in traces)
    chosen=[d for d in traces if d['core_selected_first'] and not d['publish_stage_rejected']]
    assert chosen and all(d['configured_horizon']==4 and len(d['frozen_candidates'])<=4 for d in chosen)
    assert any(x['first_metre'] for d in chosen for x in d['query_trace'] if x['source']==0)
    assert any(x['tangent_used'] for d in chosen for x in d['first_goal_scores'])
    print('AUDIT',name,r['block_id'],failure or 'SUCCESS',len(terms),'terminals',count,'aborted')
if __name__=='__main__':
    action,arg=sys.argv[1:]
    assert action in ('run','audit')
    if action=='run':run(int(arg))
    audit(int(arg))
