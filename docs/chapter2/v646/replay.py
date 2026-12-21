"""Read archived signals only. Run with python3 -B replay.py (NumPy)."""
from pathlib import Path
import csv, hashlib, math, json, re
import numpy as np
D=Path(__file__).resolve().parent
H=Path.home()
assert __debug__
def rows(p):return list(csv.DictReader(p.open()))
def save(name,data):
    with (D/(name+'.csv')).open('w') as f:
        w=csv.DictWriter(f,list(data[0]),lineterminator='\n')
        w.writeheader()
        for r in data:w.writerow({k:round(v,5) if isinstance(v,float) else v for k,v in r.items()})
def fields(l):return dict(re.findall(r'(\w+)=([^ ]+)',l))
def xy(s):return tuple(map(float,s.split(',')))
def wall(l):return float(re.search(r'\[(\d+\.\d+)\]',l)[1])
def gain(c):
    return sorted([1]+sorted(range(2,len(c)+1),key=lambda i:(c[i-1]['euclidean_distance_m']/math.sqrt(c[i-1]['frontier_size']),i))[:3])
def candidate(e,k,d):
    z=json.loads((e/f'decision_{d}_traces.json').read_text())
    c=sorted(z['candidate_pool_pre_truncation']['valid_candidates'],key=lambda x:x['sorted_rank'])
    ds=[x['euclidean_distance_m'] for x in c]
    assert ds==sorted(ds) and c
    old=list(range(1,min(4,len(c))+1))
    assert old==[v['sorted_rank'] for v in c if v['admitted_to_pool']]
    chosen,=[v['sorted_rank'] for v in c if v['pooled_candidate_id']==z['selected_sequence'][0]]
    alt=gain(c); assert 1 in alt and len(alt)==len(old) and chosen in old
    large=sorted(range(1,len(c)+1),key=lambda i:-c[i-1]['frontier_size'])
    def ids(x):return ' '.join(map(str,x))
    def big(x):return sum(c[i-1]['frontier_size']>=100 for i in x)
    kept=len(set(old)&set(alt))
    pools.append(dict(**k,decision=d,N=len(c),distance=ids(old),gain=ids(alt),lost=ids(sorted(set(old)-set(alt))),
        changed=int(old!=alt),pick=chosen,lost_pick=int(chosen not in alt),lost2=int(2 in old and 2 not in alt),
        lost3=int(3 in old and 3 not in alt),max_rank=max(alt),big_total=big(large),big_old=big(old),big_gain=big(alt),
        largest_old=int(large[0] in old),largest_gain=int(large[0] in alt),unobserved_edges=len(old)**2-kept**2,
        sizes=ids(x['frontier_size'] for x in c),distances=ids(round(v,3) for v in ds)))
def examine(r):
    n=r['id']; m=r['method']; b=r['block']
    e=H/('TAG_CH2_V'+n[:3])/'runs'/n/'episode'
    q=json.loads((e/'episode_request.json').read_text())
    assert q['seed_recorded']==int(r['seed'])==seeds.setdefault(b,int(r['seed']))
    assert q['start_alias']==b[:2] and q['repetition']==int(b[-1])
    assert q['algorithm_id']==('ORIGINAL_MRTSP' if m=='O4' else 'FULL_PLANCOST_DA_DIRECTION_V1')
    pars=json.loads((e/'prestart_parameter_readback.json').read_text())['parameter_results']['/frontier_explorer']
    par={z['name']:z['actual_value'] for z in pars if z['status']=='PASS'}
    assert par['frontier_visit_tolerance']==.4 and par['goal_preemption_complete_if_within_m']==.5
    assert par['goal_preemption_lidar_min_reveal_length_m']==.5
    ev=[json.loads(l) for l in (e/'metrics/episode_boundary_events.jsonl').read_text().splitlines()]
    assert [v['event'] for v in ev]==['EXPLORATION_STARTED','FRONTIER_EXHAUSTED','RETURN_SUCCEEDED']
    start,end,finish=[v['sim_time_ns']/1e9 for v in ev]
    od=[json.loads(l) for l in (e/'nav_diagnostic/odom_pose.jsonl').read_text().splitlines()]
    u,t,x,y=np.array([[v['receive_monotonic_ns']/1e9,v['header_stamp_ns']/1e9,*[v['payload']['position'][a] for a in 'xy']] for v in od if v['record_validity']=='VALID']).T
    assert np.all(np.diff(u)>0) and min(np.diff(t))>=0 and t[0]<=start<end<=t[-1]
    s=np.r_[0,np.cumsum(np.hypot(np.diff(x),np.diff(y)))]
    def sim(v):return np.interp(v,u,t)
    def pos(v):return [np.interp(v,u,a) for a in (x,y)]
    def length(v,w):return np.interp(w,u,s)-np.interp(v,u,s)
    log=(e/'frontier_explorer.log').read_text()
    gt={}; term={}; obs=[]; grid=[]; cause={}; valid=[]
    for l in log.splitlines():
        a=fields(l)
        if 'CH2_TIMING phase=goal_response ' in l:
            assert a['accepted']=='1'
            gt[int(a['dispatch'])]=int(a['ns'])/1e9
        if 'CH2_TIMING phase=terminal ' in l:term[int(a['dispatch'])]=(int(a['ns'])/1e9,wall(l))
        if 'PREEMPTION_EVALUATED ' in l:cause[int(a['dispatch_id'])]=l.split('cancel_reason=')[1]
        if 'PREEMPTION_SKIPPED_ACTIVE_GOAL_VALID ' in l:valid.append((int(a['dispatch_id']),wall(l)))
        if 'PREEMPTION_SKIPPED_NO_STABLE_REPLACEMENT ' in l and m!='O4':obs.append((wall(l),a))
        if 'FRONTIER_GRID_CHECK phase=dispatch ' in l and a['result']=='PASS':grid.append(a)
    accepted=re.findall(r'dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=(\w+)',log)
    results=re.findall(r'dispatch_id=(\d+) NavigateToPose terminal_status=([456]) goal_uuid=(\w+)',log)
    assert sorted(accepted)==sorted((i,g) for i,_,g in results) and len(results)==len(gt)==len(term)==len(grid)+1
    assert set(gt)==set(term)==set(range(1,len(gt)+1))
    active=sum(sim(term[i][0])-sim(gt[i]) for i in range(1,len(gt)))
    windows=[(sim(gt[i]),sim(term[i][0])) for i in range(1,len(gt))]
    assert all(a<=b for a,b in windows) and all(a[1]<=b[0] for a,b in zip(windows,windows[1:]))
    twists=[z['payload']['twist'] for z in od if z['record_validity']=='VALID']
    vv=[(math.hypot(z['linear_x'],z['linear_y']),abs(z['angular_z'])) for z in twists]
    stationary=np.zeros(len(windows))
    part=dict(move=0.,turn=0.,still_active=0.,still_gap=0.,unknown=0.)
    for j,(l,h) in enumerate(zip(t,t[1:])):
        l0,h0=max(l,start),min(h,end)
        if h0<=l0:continue
        if h-l>=.25:key='unknown'
        elif (vv[j][0]+vv[j+1][0])/2>=.05:key='move'
        elif (vv[j][1]+vv[j+1][1])/2>=.1:key='turn'
        elif any(a<=(l0+h0)/2<b for a,b in windows):key='still_active'
        else:key='still_gap'
        if key=='still_active':
            stationary[next(i for i,(a,b) in enumerate(windows) if a<=(l0+h0)/2<b)]+=h0-l0
        part[key]+=h0-l0
    assert abs(sum(part.values())-(end-start))<1e-5
    assert abs(finish-start-float(r['total_s']))<.002
    mat=0
    if m!='O4':
        for l in (e/'tag_ch2_online.log').read_text().splitlines():
            if 'CH2_TIMING phase=matrix ' in l:
                a=fields(l); mat+=sim(int(a['end_ns'])/1e9)-sim(int(a['ns'])/1e9)
    base=dict(block=b,method=m,id=n)
    stages.append(dict(**base,goals=len(grid),**part,active_s=active,outside_s=end-start-active,matrix_s=mat,
        return_s=finish-end,total_s=finish-start,near=sum('within_m' in z for z in cause.values()),
        stable=sum('STABLE_REPLACEMENT' in z for z in cause.values()),cancels=len(cause)))
    for i,(left,right) in enumerate(windows,1):
        actions.append(dict(**base,dispatch=i,sim_s=right-left,still_s=stationary[i-1],odom_m=length(gt[i],term[i][0]),reason=cause.get(i,'terminal')))
    if m=='J-DA':
        for i,a in enumerate(grid,1):candidate(e,dict(**base,dispatch=i),a['decision'])
    seen={}; zeros=set()
    for stamp,a in obs:
        i=int(a['dispatch_id']); v,w=term[i]; k=v-(w-stamp)
        assert a['active_dispatch']==a['dispatch_id'] and float(a['remaining_m'])>.5 and int(a['candidates'])>0
        assert gt[i]-.01<=k<=v and a['hits']=='1' and a['required']=='2'
        ref=xy(a['replacement_ref']); goal=xy(a['replacement_goal'])
        z=float(a['reveal_m'])==0
        old=seen.get(i)
        match=bool(old and math.dist(old[1],ref)<.4 and math.dist(old[2],goal)<.4)
        reset=bool(old and any(j==i and old[0]<h<stamp for j,h in valid))
        strict=bool(match and not reset and z and old[3] and int(a['map_generation'])>old[4])
        why=cause.get(i,'terminal')
        tail=length(k,v); dt=sim(v)-sim(k)
        # Optimistic exposure only. Include confirmation latency, no assumption about next map content.
        cut=min(v,np.interp(sim(k)+.5,t,u))
        remain=max(0.,sim(v)-sim(cut))
        path=length(cut,v)
        shortcut=''
        if i<len(grid):
            g=grid[i]; assert g['target']=='odom'
            nxt=[float(g['x']),float(g['y'])]
            shortcut=path+math.dist(pos(v),nxt)-math.dist(pos(cut),nxt)
        if m=='J-DA' and not old and z and tail>=1:
            for lag in (0,.5,1,2):
                anchor=min(v,np.interp(sim(k)+lag,t,u))
                span=length(anchor,v)
                assert i<len(grid)
                sensitivity.append(dict(**base,dispatch=i,lag_s=lag,residual_m=span,residual_s=sim(v)-sim(anchor),
                    shortcut_m=span+math.dist(pos(v),nxt)-math.dist(pos(anchor),nxt)))
        out=dict(**base,dispatch=i,remaining_m=float(a['remaining_m']),
            probe=int(not old and z and float(a['remaining_m'])>=1),first=int(not old),first_zero=int(z and i not in zeros),reveal=float(a['reveal_m']),
            tail_m=tail,sim_s=dt,wall_s=w-stamp,after_05_m=path,after_05_s=remain,straight_proxy_m=shortcut,
            again=int(bool(old)),same=int(match),valid_reset=int(reset),two_zero_match=int(strict),
            map=a['map_generation'],ref=a['replacement_ref'],goal=a['replacement_goal'],reason=why)
        tails.append(out)
        seen[i]=(stamp,ref,goal,z,int(a['map_generation']))
        if z:zeros.add(i)
sensitivity=[];actions=[];pools=[];tails=[];stages=[];seeds={}
for ver in ('642','645'):
    root=H/('TAG_CH2_V'+ver)
    hashes=(root/'readfinal'/(root.name+'.sha256')).read_text().splitlines()
    assert hashes
    for h in hashes:assert hashlib.sha256((H/h[66:]).read_bytes()).hexdigest()==h[:64]
    print(ver,len(hashes))
for r in rows(D.parent/'v645/comparison.csv'):
    if r['method'] in ('J-DA','J-Full','O4'):examine(r)
prev=rows(D.parent/'v645/observations.csv')
assert len(prev)==len(tails)==71 and len(stages)==15 and len(pools)==40
for a,b in zip(prev,tails):
    assert a['id']==b['id'] and int(a['dispatch'])==b['dispatch'] and int(a['first'])==b['first']
    assert float(a['reveal_m'])==b['reveal'] and a['replacement_ref']==b['ref'] and a['replacement_goal']==b['goal']
    assert abs(float(a['tail_m'])-b['tail_m'])<.00051 and abs(float(a['wall_to_terminal_s'])-b['wall_s'])<.00051
focus=[z for z in tails if z['method']=='J-DA' and z['first'] and z['reveal']==0 and z['tail_m']>=1]
assert len(focus)==9 and any(z['again'] and not z['same'] for z in tails)
assert any(z['reveal']>0 for z in tails) and any(z['lost2'] for z in pools)
assert len(sensitivity)==36 and any(z['straight_proxy_m']=='' for z in tails)
for name,data in [('sensitivity',sensitivity),('actions',actions),('tails',tails),('focus',focus),('pools',pools),('time',stages)]:save(name,data)

def total(group,key):return sum(z[key] for z in group)
def average(group,key):return total(group,key)/len(group)
report=[]
for m in ['O4','J-DA','J-Full']:
    sub=[z for z in stages if z['method']==m]
    report.append((m,{k:round(average(sub,k),4) for k in list(sub[0])[4:14]}))
    if m=='O4':continue
    sub=[z for z in tails if z['method']==m]
    report.append((m,{k:total(sub,k) for k in ['first','again','same','two_zero_match','probe']}))
for lag in (0,.5,1,2):
    sub=[z for z in sensitivity if z['lag_s']==lag]
    report.append((lag,{k:round(total(sub,k)/5,4) for k in ('residual_m','residual_s','shortcut_m')}))
for b in [*seeds,'all']:
    sub=[z for z in pools if b in (z['block'],'all')]
    report.append((b,{k:total(sub,k) for k in ('changed','lost_pick','lost2','lost3','big_total','big_old','big_gain','unobserved_edges')}))
(D/'results.txt').write_text('STRUCTURED_TEST_RESULT\n'+'\n'.join(str(x) for x in report)+'\n')
