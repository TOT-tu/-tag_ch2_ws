"""Offline replay. Argument is the evidence checkout, output is beside this file."""
import csv
import json
import re
import sys
from pathlib import Path
from statistics import mean, median

D = Path(__file__).resolve().parent
root = Path(sys.argv[1])
base = root/'TAG_CH2_V650/runs'
new = root/'TAG_CH2_V655/runs'
refs = [650016,650038,650061,650018,650041,650067]
configs = {2:(2,450),4:(4,450),6:(4,900),8:(6,1500)}
order = [2,6,8,6,8,2,8,2,6,8,6,2,2,8,6,6,2,8]

def read(p):
    return json.loads(p.read_bytes())

def save(name,data):
    with (D/(name+'.csv')).open('w') as f:
        w=csv.DictWriter(f,fieldnames=list(data[0]),lineterminator='\n')
        w.writeheader()
        for r in data:
            w.writerow({k:round(v,9) if isinstance(v,float) else v for k,v in r.items()})

def stats(ds):
    times=[r['matrix_s'] for r in ds]
    solved=[r for r in ds if r['solved']]
    geom=[r for r in ds if r['geometry']]
    return dict(rounds=len(ds),matrix_median_s=median(times),matrix_max_s=max(times),
                truncated=sum(r['truncated'] for r in ds),solved=len(solved),
                shortened=sum(r['shortened'] for r in solved),clamped=sum(r['clamped'] for r in solved),
                confirmed_changes=sum(r["changed"] for r in geom),confirmed_waste=sum(r["discarded"] for r in geom if r["changed"]),
                geometry_invalid=len(geom),geometry_waste=sum(r['discarded'] for r in geom),
                geometry_before_query=sum(r['submitted']==0 for r in geom),
                geometry_with_query=sum(r['submitted']>0 for r in geom))

runs=[]; rounds=[]; cold=[]
paths=[base/str(i) for i in refs]+sorted(new.glob('655*'))
for folder in paths:
    r=read(folder/'receipt.json')
    q=r['request']
    n=q['run_id']
    assert int(folder.name)==n
    if r['state']=='COLD':
        assert not r['starts'] and n in (655004,655008,655017)
        t=read(new/str(n+100)/'receipt.json')['request']
        assert t['recovery_of']==n and all(t[k]==q[k] for k in ('block','seed','method','slot','order','start'))
        cold.append(dict(slot=n,recovery=n+100,block=q['block'],method=q['method']))
        continue
    assert r['state']=='RECORDED' and r['endpoint']=='PASS' and r['starts']==1 and r['first_return']
    m=4 if n in refs else order[q['slot']-655001]
    h,budget=configs[m]
    label=f'M{m}H{h}'
    assert q['method']==('JDA' if m==4 else 'JDA_'+label)
    e=folder/'episode'
    params=read(e/'prestart_parameter_readback.json')['parameter_results']
    for values in params.values():
        assert all(v['status']=='PASS' and v['actual_value']==v['expected_value'] for v in values)
    p={v['name']:v['actual_value'] for v in params['/tag_ch2_online_decision_node']}
    expected=dict(max_candidates=m,planning_horizon=h,query_budget=m*m,
        full_plancost_episode_query_budget=budget,episode_query_budget=450,dp_budget=32,
        query_deadline_s=10,decision_cycle_duration_s=24,da_direction_gate=True,
        reverse_guard=True,path_tangent=True,tag_ch2_selection_strategy='FULL_PLANCOST_DA_DIRECTION_V1')
    assert all(p[k]==v for k,v in expected.items()),n
    meta=dict(run=n,slot=q['slot'],scene=q['scene'],start=q['start'],block=q['block'],seed=q['seed'],config=label)
    boundaries=re.findall(r'\[(\d+)\.(\d{9})\].*?Published episode boundary event: (\{.*\})',(e/'explorer.log').read_text())
    assert [json.loads(x)['event'] for _,_,x in boundaries]==['EXPLORATION_STARTED','FRONTIER_EXHAUSTED','RETURN_SUCCEEDED']
    a,z=[int(u+v) for u,v,_ in boundaries[:2]]
    wall=(z-a)/1e9
    timings=re.findall(r'phase=matrix .*?decision=(\d+) ns=(\d+) end_ns=(\d+)',(e/'online.log').read_text())
    ds=[]; total=0
    for i,u,v in timings:
        d=read(e/f'decision_{i}.json')
        t=read(e/f'decision_{i}_traces.json')
        assert int(i)==d['decision_id']==t['decision_id']
        count=d['candidate_pool_pre_truncation']['valid_count_before_truncation_n']
        submitted=t['submitted_q']
        total+=submitted
        assert d['submitted_queries']==submitted and not t['submission_uncertain_query_count']
        if 'INITIAL_FREEZE_ACQUIRE' in d['reason']:
            assert submitted==d['episode_cumulative_query_count']==0
        else:
            assert total==d['episode_cumulative_query_count'],(n,i,total)
        solved=d['solved_horizon'] is not None
        bad=[x for x in t['currency_diagnostics'] if x['geometry_incompatible']]
        geometry=bool(bad) and not solved
        if geometry:
            assert submitted==d['discarded_query_count']
        changed=any(x["frozen_"+k+"_geometry"]!=x["current_"+k+"_geometry"] for x in bad for k in ("occupancy","cost"))
        if solved:
            assert d['horizon_clamped_by_candidate_count']==(min(m,count)<h)
            assert d['horizon_shortened_by_infeasibility']==(d['solved_horizon']<min(m,count,h))
        ds.append(dict(**meta,decision=int(i),valid=count,truncated=int(count>m),submitted=submitted,
            discarded=d['discarded_query_count'],matrix_s=(int(v)-int(u))/1e9,dp_ms=t['dp_compute_time_ms'],
            solved=int(solved),horizon=d['solved_horizon'],clamped=int(d['horizon_clamped_by_candidate_count']),
            shortened=int(d['horizon_shortened_by_infeasibility']),geometry=int(geometry),changed=int(changed),reason=d['reason']))
    assert len(ds)==len(set(x['decision'] for x in ds))==len(list(e.glob('decision_*_traces.json'))),n
    assert total==max(read(f)['episode_cumulative_query_count'] for f in e.glob('decision_*_traces.json'))
    log=(e/'explorer.log').read_text()
    stalls=re.findall(r'NO_PROGRESS_MEMORY dispatch_id=(\d+) x=(\S+) y=(\S+)',log)
    stalled_s=0
    for k,x,y in stalls:
        uid,=re.findall(fr'dispatch_id={k} NavigateToPose goal accepted goal_uuid=(\w+)',log)
        states={}
        for line in (e/'nav_diagnostic/navigate_status.jsonl').read_text().splitlines():
            event=json.loads(line)
            if event['goal_uuid']==uid:
                states.setdefault(event['event_type'],event['latest_clock_ns'])
        stalled_s+=(states['CANCELED']-states['EXECUTING'])/1e9
    rounds.extend(ds)
    seconds=sum(x['matrix_s'] for x in ds)
    runs.append(dict(**meta,**{k:r[k] for k in ('endpoint','first_return','roi','explore_distance_m','explore_time_s','return_time_s','total_time_s','reverse120')},
        stalls=len(stalls),stall_active_s=stalled_s,queries=total,wall_s=wall,matrix_sum_s=seconds,matrix_pct=100*seconds/wall,**stats(ds)))
assert len(runs)==24 and len(cold)==3 and {x['recovery'] for x in cold}=={655104,655108,655117}
runs.sort(key=lambda x:(x['block'],x['config']))
for x in runs:
    group=[r for r in runs if r['block']==x['block']]
    assert len(group)==4 and len({r['config'] for r in group})==4 and len({(r['seed'],r['start'],r['scene']) for r in group})==1
    ref,=[r for r in group if r['config']=='M4H4']
    x.update(ref=ref['run'],delta_m=x['explore_distance_m']-ref['explore_distance_m'],
             delta_total_s=x['total_time_s']-ref['total_time_s'],query_ratio=x['queries']/ref['queries'])
groups=[]
for scene in ('bookstore','corridor','all'):
    for m,(h,_) in configs.items():
        label=f'M{m}H{h}'
        g=[x for x in runs if x['config']==label and scene in ('all',x['scene'])]
        assert len(g)==(6 if scene=='all' else 3)
        ds=[x for x in rounds if x['run'] in {y['run'] for y in g}]
        st=stats(ds)
        s=dict(scene=scene,config=label,n=len(g),**{k:mean(x[k] for x in g) for k in
            'explore_distance_m explore_time_s return_time_s total_time_s reverse120 queries wall_s matrix_sum_s matrix_pct'.split()},**st)
        for k in ('truncated','shortened','clamped'):
            s[k+'_pct']=100*s[k]/s['rounds' if k=='truncated' else 'solved']
        groups.append(s)
save('summary',groups);save('paired',runs);save('rounds',rounds);save('cold',cold)
print(len(runs),len(rounds),len(cold))
