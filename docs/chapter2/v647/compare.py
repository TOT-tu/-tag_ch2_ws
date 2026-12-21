"""Reconcile matched episodes after independent audit. No new ROS queries."""
from pathlib import Path
import csv,json,re,math,statistics
import numpy as np
D=Path(__file__).resolve().parent
W=Path.home()/'TAG_CH2_V647'
def read(p):return json.loads(p.read_bytes())
def rows(p):return list(csv.DictReader(p.open()))
def lines(p):return [json.loads(l) for l in p.read_text().splitlines()]
def fields(l):return dict(re.findall(r'(\w+)=([^ ]+)',l))
def save(name,data):
    assert data
    with (D/(name+'.csv')).open('w') as f:
        w=csv.DictWriter(f,list(data[0]),lineterminator='\n')
        w.writeheader();w.writerows(data)
assert __debug__
old=rows(D.parent/'v645/comparison.csv')
base=[z for z in old if z['method']=='J-DA']
obs=rows(D.parent/'v645/observations.csv')
out=[];tails=[];blocks=[];probes=[]
for j,prev in enumerate(base,1):
    b=prev['block']; n=647000+j
    if (W/f'{n+10}.audit').exists():n+=10
    e=W/'runs'/str(n)/'episode'
    q=read(e/'episode_request.json')
    audit=(W/f'{n}.audit').read_text()
    if n==647005:
        assert 'AssertionError' in audit and "log.count('Return-to-start goal accepted')==1" in audit
        assert (W/f'{n}.rc').read_text().strip()=='0'
    else:assert f'AUDIT {n} {b} SUCCESS' in audit
    assert q['seed_recorded']==int(prev['seed']) and q['start_alias']==b[:2]
    met=read(e/'metrics/episode_interval_metrics.json')
    log=(e/'frontier_explorer.log').read_text()
    par=read(e/'prestart_parameter_readback.json')
    actual={r['name']:r['actual_value'] for a in par['parameter_results'].values() for r in a}
    assert actual['early_zero_recheck'] is True and actual['da_direction_gate'] is True
    assert actual['reserve_largest_frontier'] is False and actual['full_plancost_episode_query_budget']==450
    assert par['parameter_spec_count']==91
    events=lines(e/'metrics/episode_boundary_events.jsonl')
    assert [z['event'] for z in events]==['EXPLORATION_STARTED','FRONTIER_EXHAUSTED','RETURN_SUCCEEDED']
    od=[z for z in lines(e/'nav_diagnostic/odom_pose.jsonl') if z['record_validity']=='VALID']
    u,t,x,y=np.array([[z['receive_monotonic_ns'],z['header_stamp_ns'],z['payload']['position']['x'],z['payload']['position']['y']] for z in od]).T
    assert min(np.diff(u))>0 and min(np.diff(t))>=0
    s=np.r_[0,np.cumsum(np.hypot(np.diff(x),np.diff(y)))]
    accepted={}; end={}; armed={}; checked={}; goals=[]; memory=[]; seen=set(); requests=[]
    for l in log.splitlines():
        a=fields(l)
        if 'CH2_TIMING phase=goal_response ' in l:
            assert a['accepted']=='1'
            accepted[int(a['dispatch'])]=int(a['ns'])
        if 'CH2_TIMING phase=terminal ' in l:
            end[int(a['dispatch'])]=(float(re.search(r'\[(\d+\.\d+)\]',l)[1]),int(a['ns']))
        if 'ZERO_RECHECK dispatch_id=' in l:
            i=int(a['dispatch_id'])
            if a['event']=='ARMED':
                assert i not in armed
                armed[i]=a
            else:
                assert i in armed and i not in checked
                checked[i]=a
        if 'CH2_TIMING phase=request ' in l:requests.append(int(a['ns']))
        if 'FRONTIER_GRID_CHECK phase=dispatch ' in l and a['result']=='PASS':
            goals.append((float(a['x']),float(a['y'])))
            d=read(e/('decision_'+a['decision']+'_traces.json'))
            c=d['candidate_pool_pre_truncation']['valid_candidates']
            assert all(x['admitted_to_pool']==(x['sorted_rank']<=4) for x in c)
        if 'NO_PROGRESS_MEMORY dispatch_id=' in l:memory.append(int(a['dispatch_id']))
    returns=log.count('Return-to-start goal accepted')
    assert len(goals)+returns==len(end)==len(accepted)
    assert all(z['episode_id']==q['episode_id'] for z in events)
    assert met['measurement_status']=='PASS' and met['episode_id']==q['episode_id']
    if n==647005:
        import sys
        sys.path.insert(0,str(W/'runner'))
        from scripts.e2.tag_ch2_simple_map_coverage_evaluator import evaluate_episode
        assert evaluate_episode(e,scene=q['scene_id'],start=q['start_name'])==read(e.parent.with_suffix('.coverage_evaluation.json'))
        assert returns==3 and log.count('RETURN_RETRY_SCHEDULED')==2
        assert re.findall(r'dispatch_id=(\d+) NavigateToPose terminal_status=(\d+)',log)[-3:]==[('15','6'),('16','6'),('17','4')]
    traces=[read(f) for f in e.glob('decision_*_traces.json')]
    assert traces and sum(d['submitted_q'] for d in traces)<=450
    assert all(not d['submission_uncertain_query_count'] for d in traces)
    chosen=[d for d in traces if d['core_selected_first'] and not d['publish_stage_rejected']]
    assert chosen and all(d['configured_horizon']==4 and len(d['frozen_candidates'])<=4 for d in chosen)
    assert any(x['first_metre'] for d in chosen for x in d['query_trace'] if x['source']==0)
    assert any(x['tangent_used'] for d in chosen for x in d['first_goal_scores'])
    repeats=sum(i<len(goals) and math.dist(goals[i-1],goals[i])<=.05 for i in memory)
    aba=sum(math.dist(a,c)<=.05 and math.dist(a,h)>.05 for a,h,c in zip(goals,goals[1:],goals[2:]))
    for l in log.splitlines():
        if 'PREEMPTION_SKIPPED_NO_STABLE_REPLACEMENT ' not in l:continue
        a=fields(l);i=int(a['dispatch_id'])
        if i in seen:continue
        seen.add(i)
        stamp,v=end[i]
        k=v-(stamp-float(re.search(r'\[(\d+\.\d+)\]',l)[1]))*1e9
        assert u[0]<=k<=v<=u[-1]
        if i in armed:assert float(a['reveal_m'])==0 and float(a['remaining_m'])>1 and a['hits']=='1'
        tails.append(dict(block=b,id=n,dispatch=i,reveal_m=float(a['reveal_m']),tail_m=round(np.interp(v,u,s)-np.interp(k,u,s),3),
            sim_s=round((np.interp(v,u,t)-np.interp(k,u,t))/1e9,3),event=checked.get(i,{}).get('event','EXPIRED' if i in armed else 'NONE')))
    confirmed=0
    for i,a in armed.items():
        assert i in seen
        z=checked.get(i,{});event=z.get('event','EXPIRED')
        delay=(int(z['ns'])-int(a['ns']))/1e9 if z else ''
        if event=='CONFIRMED':
            assert delay>=.5 and int(z['map'])>int(a['map'])
            assert f'PREEMPTION_CANCEL_ACCEPTED dispatch_id={i} ' in log
            assert f'dispatch_id={i} NavigateToPose terminal_status=5 ' in log
            # ZERO_RECHECK uses sim ns. Request and Action stamps use steady ns.
            assert accepted[i]<end[i][1]
            assert not any(accepted[i]<=v<end[i][1] for v in requests)
            confirmed+=1
        probes.append(dict(block=b,id=n,dispatch=i,map1=a['map'],map2=z.get('map',''),delay_s=delay,event=event))
    cur=[z for z in tails if z['id']==n and z['reveal_m']==0]
    before=[z for z in obs if z['block']==b and z['method']=='J-DA' and z['first']=='1' and float(z['reveal_m'])==0]
    def dist(g):return round(sum(float(x['tail_m']) for x in g),3)
    totals=sum(read(f)['submitted_q'] for f in e.glob('decision_*_traces.json'))
    blocks.append(dict(block=b,id=n,queries=totals,goals=len(goals),armed=len(armed),confirmed=confirmed,no_progress=len(memory),
        repeats=repeats,aba=aba,old_count=len(before),new_count=len(cur),old_tail=dist(before),new_tail=dist(cur),delta=round(dist(cur)-dist(before),3)))
    for z in old:
        if z['block']==b and z['method'] in ('O4','O12','J-DA'):
            out.append({k:z[k] for k in ['block','method','id','seed','explore_m','explore_s','total_s','first_return']})
    out.append(dict(block=b,method='V647',id=n,seed=q['seed_recorded'],explore_m=met['explore_distance_m'],
        explore_s=met['explore_time_s'],total_s=met['total_time_s'],first_return=int(log.count('Return-to-start goal accepted')==1)))
    print(blocks[-1],out[-1])
assert len(out)==20
save('comparison',out);save('blocks',blocks);save('tails',tails)
if probes:save('probes',probes)
for m in ('O12','O4','J-DA','V647'):
    print(m,[statistics.mean(float(z[k]) for z in out if z['method']==m) for k in ['explore_m','explore_s','total_s','first_return']])
