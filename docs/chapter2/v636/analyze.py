"""Read-only analysis of the 60 original attempts. Run with PYTHONPATH=. from repository root."""
import csv, json, math, re, itertools, statistics as st
from collections import Counter,defaultdict
from pathlib import Path
from scripts.e2.formal_slot import row_for
from scripts.e2 import tag_ch2_simple_map_coverage_evaluator as roi_eval
from scripts.e2.v635_calibrate import grade
from scripts.e2.tag_ch2_simple_map_coverage_evaluator import evaluate_episode

OUT=Path(__file__).resolve().parent
def load(f):
    return json.loads(f.read_bytes())

def write(name, rows):
    with (OUT/(name+'.csv')).open('w') as f:
        w=csv.DictWriter(f,fieldnames=list(dict.fromkeys(k for r in rows for k in r)),lineterminator='\n')
        w.writeheader()
        for r in rows:
            w.writerow({k:round(v,7) if isinstance(v,float) else v for k,v in r.items()})

def exact(edges,m,h):
    for k in range(h,0,-1):
        costs={}
        for seq in itertools.permutations(range(1,m+1),k):
            val=sum(edges[i,j] for i,j in zip((0,)+seq,seq))
            if math.isfinite(val):
                costs[seq[0]]=min(costs.get(seq[0],math.inf),val)
        if costs:
            return k,costs
    return 0,{}

def matrix(d):
    m=d['candidate_count']
    q=d['query_trace']
    if not m or d['resolved_relation_count']!=m*m:
        return {}
    assert len(q)==len(d['query_diagnostics'])==m*m
    edges={}
    for a,b in zip(q,d['query_diagnostics']):
        assert a['submitted'] and b['action_terminal_confirmed']
        if b['status_name']=='NO_VALID_PATH':
            assert b['planner_error_code']==208 and a['cost_after_status']=='NOT_EVALUATED'
            v=math.inf
        else:
            assert b['status_name']=='SUCCESS' and a['cost_after_status']=='FINITE'
            v=a['cost_after']
        edges[a['source'],a['target']]=v
    assert len(edges)==m*m
    h=min(m,3)
    k,costs=exact(edges,m,h)
    record=dict(cap=h,enum_k=k,shortened=int(k<h),infinite=sum(not math.isfinite(v) for v in edges.values()))
    if not d['solved_horizon']:
        return record
    assert k==d['solved_horizon']
    t=d['solved_layer_first_targets']
    observed={a['first']:a['fixed_first_cost'] for a in t if a['feasible_at_solved_horizon']}
    assert set(costs)==set(observed)
    assert all(abs(costs[i]-observed[i])<.0003 for i in costs)
    band=[a for a in t if a['in_cost_band']]
    chosen=d['core_selected_first']
    best=min(observed.values())
    assert chosen in {a['first'] for a in band}
    gap=observed[chosen]-best
    assert gap<=.10*best+.0003
    record.update(min_cost=best,band=len(band),changed=int(gap>.0003),excess=gap,heading=int(d['motion_heading_valid']))
    if d['selection_strategy']=='FULL_PLANCOST_DA_DIRECTION_V1':
        da=max(a['distance_advantage_m'] for a in band)
        cur=next(a for a in band if a['first']==chosen)
        record['direction_flip']=int(da-cur['distance_advantage_m']>.0003)
    return record

def analyze(row):
    n=int(row['run_id'])
    plan=row_for(n-635000)
    i=int(row['slot'])
    assert plan['block_id']==row['block'] and plan['formal_run_id']==n
    assert plan['plan_key']==row_for(i)['plan_key'] and plan['method']==row['method']
    p=Path(plan['evidence_path'])
    e=p/'episode'
    assert load(p.with_suffix('.identity.json'))['entry']['plan_key']==plan['plan_key']
    seed=load(e/'gazebo_seed_check.json')
    assert seed['seed']==plan['seed'] and seed['status']=='GAZEBO_CLI_CONFIRMED'
    start,=[a for a in load(e/'runtime_stop_timeline.json')['events'] if a['kind']=='START_RESPONSE']
    assert start['accepted'] and 'start_request_state=SENT_CONFIRMED' in (e/'process_cleanup_summary.txt').read_text()
    log=(e/'frontier_explorer.log').read_text()
    goals=re.findall(r'NavigateToPose goal accepted goal_uuid=(\w+)',log)
    terms=re.findall(r'NavigateToPose terminal_status=([456]) goal_uuid=(\w+)',log)
    assert len(goals)==len(set(goals)) and sorted(goals)==sorted(u for s,u in terms)
    r=dict(slot=i,id=n,block=row['block'],scene=row['block'][0],method=row['method'],seed=seed['seed'],status=row['status'],
           goals=len(goals),cancel=sum(s=='5' for s,u in terms),abort=sum(s=='6' for s,u in terms),
           no_progress=log.count('cancel_reason=FULL_NAVIGATION_NO_PROGRESS'))
    if r['status']=='SUCCESS':
        met=load(e/'metrics/episode_interval_metrics.json')
        assert met['episode_id']==plan['episode_id'] and met['measurement_status']=='PASS'
        assert terms[-1]==('4',met['return_goal_uuid'])
        for phase in ('explore','return','total'):
            for dim in ('distance_m','time_s'):
                col=phase+'_'+dim
                r[col]=met[col]
        for dim in ('distance_m','time_s'):
            assert abs(r['total_'+dim]-r['explore_'+dim]-r['return_'+dim])<1e-5
        assert abs(float(row['explore_s'])-r['explore_time_s'])<.001
        cv=load(p.with_suffix('.coverage_evaluation.json'))
        assert cv==evaluate_episode(e,scene=plan['scene_id'],start=plan['start_name'])
        assert cv['formal_coverage_qualification']==row['original_coverage_qualification']
        r['qualified']=int(cv['formal_coverage_qualification']=='FIXED_ROI_METRIC_QUALIFIED')
        r['supplement']=grade(cv['landmarks'])['status']
        events=list(map(json.loads,(e/'metrics/episode_boundary_events.jsonl').read_text().splitlines()))
        t0,t1,t2=[x['sim_time_ns']/1e9 for x in events]
        assert abs(t1-t0-r['explore_time_s'])<1e-5 and abs(t2-t1-r['return_time_s'])<1e-5
        frames=[x for x in cv['snapshots'] if x['name'] not in ('return_succeeded','cleanup_final')]
        end,=[x for x in frames if x['name']=='exploration_end']
        r['roi_pct']=end['indoor_map_coverage_percent']
        r['end_lag_s']=t1-end['map_stamp_ns']/1e9
        if r['qualified']:
            r['coverage']=r['roi_pct']
            hit=sorted(x['map_stamp_ns']/1e9 for x in frames if x['indoor_map_coverage_percent']>=80 and t0<=x['map_stamp_ns']/1e9<=t1)
            if hit:
                r['first80_s']=hit[0]-t0
                samples=list(csv.DictReader((e/'metrics/episode_timeseries.csv').open()))
                def near(t):
                    return min(samples,key=lambda x:abs(float(x['sim_time_s'])-t))
                a,b=near(t0),near(hit[0])
                r['sync_gap_s']=max(abs(float(x['sim_time_s'])-t) for x,t in [(a,t0),(b,hit[0])])
                if r['sync_gap_s']<=.55:
                    r['approx80_m']=float(b['distance_m'])-float(a['distance_m'])
    elif r['status']=='HOLD':
        assert n==635034 and not (e/'metrics/episode_interval_metrics.json').exists()
    else:
        assert load(e/'runtime_stop_trigger.json')['reason']==r['status']
        root=e/"metrics/full_map_artifacts"
        manifest=load(root/"artifact_manifest.json")
        last,=[x for x in manifest["files"] if x["name"]=="terminal_failure_last_valid" and x["status"]=="VALID"]
        gz=load(e/"gazebo_initial_entity_pose.json")
        roi,pts=roi_eval.engineering_reference(e,plan["scene_id"],plan["start_name"],manifest,gz)
        _,xy,detail=roi_eval.start_transform(gz,load(root/manifest["tf_file"]))
        meta,grid,*_=roi_eval.load_snapshot(root,last)
        v=roi_eval.evaluate_snapshot(meta,grid,roi,pts,(float(detail["world_to_map_yaw_rad"]),*xy))
        r.update(last_unqualified_roi_pct=v["indoor_map_coverage_percent"],last_map_ns=meta["stamp_ns"])
    decisions=[]
    if r['method']!='O':
        data=load(e/'decision_navigation_closure_summary.json')['decisions']
        for a in data:
            num=a['decision_id']
            d=load(e/f'decision_{num}_traces.json')
            raw=load(e/f'decision_{num}.json')
            assert d['decision_id']==num and raw['query_cleanup_confirmed']
            assert raw['submitted_queries']==d['submitted_q'] and d['submission_uncertain_query_count']==0
            decisions.append(dict(id=n,method=r['method'],decision=num,discarded=d['discarded_query_count'],published_status=d['published_full_plancost_status'],queries=d['submitted_q'],
                dp_ms=d['dp_compute_time_ms'],dp_calls=d['dp_solve_calls'],matrix=d['matrix_query_status'],
                truncated=int(d['currency_diagnostics_truncated']),dispatched=int(a['navigate_goal_uuid'] in goals),
                rejected=int(d['publish_stage_rejected']),reason=raw['reason'],**matrix(d)))
        r.update(rounds=len(data),queries=sum(x['queries'] for x in decisions),dp_ms=sum(x['dp_ms'] for x in decisions))
        if r['status']=='GLOBAL_BUDGET':
            assert r['queries']==raw['episode_cumulative_query_count'] and 0<=450-r['queries']<raw['candidate_count']**2
            assert 'EPISODE_QUERY_BUDGET_EXHAUSTED_BEFORE_MATRIX' in raw['reason']
    return r,decisions

def run():
    runs=[]; decisions=[]
    for row in csv.DictReader((OUT.parent/'v635l/started.csv').open()):
        try:
            r,d=analyze(row)
        except Exception:
            print('Check slot',row['slot'])
            raise
        runs.append(r)
        decisions.extend(d)
    assert len(runs)==len(set(r['id'] for r in runs))==60
    write('episodes',runs)
    write('decisions',decisions)
    return runs,decisions

if __name__=='__main__':
    run()
