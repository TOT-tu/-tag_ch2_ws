"""Read-only paired analysis. Archive directories under HOME. Run with assertions."""
from pathlib import Path
import json, csv, re, sys
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

D=Path(__file__).resolve().parent
H=Path.home()
old=list(csv.DictReader((D.parent/'v642/comparison.csv').open()))
blocks=list(dict.fromkeys(r['block'] for r in old))
methods=['O12','O4','J4','J-DA','J-Full']
def read(p):return json.loads(p.read_bytes())
def lines(p):return [json.loads(x) for x in p.read_text().splitlines()]
def save(name,rows):
    with (D/(name+'.csv')).open('w') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator='\n')
        w.writeheader()
        w.writerows(rows)
def folder(n):
    p=H/('TAG_CH2_V'+str(n)[:3])/'runs'
    if n<640000:return next(p.glob('*_'+str(n)+'/episode'))
    return p/str(n)/'episode'
def values(line):return dict(re.findall(r'(\w+)=([^ ]+)',line))
records=[]; pools=[]; tails=[]; tracks={}; seeds={}
def examine(b,m,n):
    e=folder(n)
    q=read(e/'episode_request.json')
    seed=read(e/'gazebo_seed_check.json')['seed']
    assert seed==q['seed_recorded']==seeds.setdefault(b,seed)
    assert q['start_alias']==b[:2] and q['repetition']==int(b[-1])
    met=read(e/'metrics/episode_interval_metrics.json')
    events=lines(e/'metrics/episode_boundary_events.jsonl')
    log=(e/'frontier_explorer.log').read_text()
    success=[x['event'] for x in events]==['EXPLORATION_STARTED','FRONTIER_EXHAUSTED','RETURN_SUCCEEDED']
    assert met['measurement_status']=='PASS' and success and met['episode_id']==q['episode_id']
    base=dict(block=b,method=m,id=n)
    rec=dict(**base,seed=seed,explore_m=round(met['explore_distance_m'],3),
        explore_s=round(met['explore_time_s'],3),total_s=round(met['total_time_s'],3),
        return_s=round(met['return_time_s'],3),success=int(success),
        first_return=int(success and log.count('Return-to-start goal accepted')==1))
    records.append(rec)
    if b in ('B0-R2','C1-R2','B1-R1') or n>=645000:
        od=[x for x in lines(e/'nav_diagnostic/odom_pose.jsonl') if x['record_validity']=='VALID']
        t,u,x,y=np.array([[z['header_stamp_ns'],z['receive_monotonic_ns'],z['payload']['position']['x'],z['payload']['position']['y']] for z in od]).T
        assert min(np.diff(t))>=0 and min(np.diff(u))>0
        s=np.r_[0,np.cumsum(np.hypot(np.diff(x),np.diff(y)))]
        start,end,finish=[v['sim_time_ns'] for v in events]
        assert t[0]<=start<end<=t[-1]
        tracks[b,m]=[(x[k]-np.interp(start,t,x),y[k]-np.interp(start,t,y)) for k in [(t>=start)&(t<=end),(t>=end)&(t<=finish)]]
    if n<645000:return
    assert 'AUDIT '+str(n)+' ' in (e.parents[2]/f'{n}.audit').read_text()
    assert rec['first_return']
    ends={}; ticks=[]; seen=set()
    for l in log.splitlines():
        if 'CH2_TIMING phase=terminal ' in l:
            a=values(l)
            ends[a['dispatch']]=(float(re.search(r'\[(\d+\.\d+)\]',l)[1]),int(a['ns']))
        if 'FRONTIER_GRID_CHECK phase=dispatch ' in l and 'result=PASS' in l:ticks.append(values(l)['decision'])
    for l in log.splitlines():
        if 'PREEMPTION_SKIPPED_NO_STABLE_REPLACEMENT ' not in l:continue
        a=values(l); i=a['dispatch_id']
        wall,ns=ends[i]
        dt=wall-float(re.search(r'\[(\d+\.\d+)\]',l)[1])
        k=ns-dt*1e9
        assert dt>=0 and u[0]<=k<=ns<=u[-1] and int(a['hits'])<int(a['required'])
        tails.append(dict(**base,dispatch=i,first=int(i not in seen),wall_to_terminal_s=round(dt,3),
            tail_m=round(np.interp(ns,u,s)-np.interp(k,u,s),3),
            **{key:a[key] for key in ['reveal_m','remaining_m','replacement_ref','replacement_goal','hits','required','candidates']}))
        seen.add(i)
    accepted=[values(l) for l in log.splitlines() if 'CH2_TIMING phase=goal_response ' in l]
    assert ticks==[v['decision'] for v in accepted[:-1]] and accepted[-1]['decision']=='0'
    assert all(v['accepted']=='1' for v in accepted)
    traces=[read(f) for f in e.glob('decision_*_traces.json')]
    rec.update(queries=sum(d['submitted_q'] for d in traces),no_progress=len(re.findall(r'PREEMPTION_EVALUATED .*?cancel_reason=.*?NO_PROGRESS',log)),dispatches=len(ticks))
    goals=[(float(v['x']),float(v['y'])) for v in map(values,log.splitlines()) if v.get('phase')=='dispatch' and v.get('result')=='PASS']
    memory=re.findall(r'NO_PROGRESS_MEMORY dispatch_id=(\d+) x=([^ ]+) y=([^ \n]+)',log)
    assert len(memory)==rec['no_progress'] and len(goals)==len(ticks)
    jumps=[]
    for k,gx,gy in memory:
        j=int(k)
        assert np.linalg.norm(np.subtract(goals[j-1],[float(gx),float(gy)]))<.001
        if j<len(goals):jumps.append(np.linalg.norm(np.subtract(goals[j],goals[j-1])))
    rec['next_jump_m']=' '.join(f'{v:.3f}' for v in jumps)
    rec['repeat_5cm']=sum(v<=.05 for v in jumps)
    assert ticks and rec['queries']<=450
    for step,i in enumerate(ticks,1):
        d=read(e/f'decision_{i}_traces.json')
        c=sorted(d['candidate_pool_pre_truncation']['valid_candidates'],key=lambda x:x['sorted_rank'])
        size=lambda z:z['frontier_size']
        big=sorted(c,key=lambda z:-size(z))
        expected=c[:4]
        if m=='J-Full' and big[0] not in expected:expected[-1]=big[0]
        assert [z for z in c if z['admitted_to_pool']]==expected,(n,i)
        a=[z for z in d['first_goal_scores'] if z['in_cost_band']]
        best=min(a,key=lambda z:z['fixed_first_cost'])
        pick=next(z for z in a if z['first']==d['selected_sequence'][0])
        assert not pick['reverse_excluded']
        change=pick!=best
        if pick['tangent_used'] and pick['direction_cos']<-.5:assert all(z['direction_cos']<-.5 for z in a)
        if change:assert pick['direction_cos']>best['direction_cos'] or best['reverse_excluded']
        pools.append(dict(**base,step=step,decision=i,count=len(c),largest=size(big[0]),miss1=int(big[0] not in expected),
            largest_rank=big[0]['sorted_rank'],second=size(big[1]) if len(c)>1 else '',miss2=int(len(c)>1 and big[1] not in expected),
            changed=int(change),rank=next(z['sorted_rank'] for z in expected if z['pooled_candidate_id']==pick['first']),
            cosine=pick['direction_cos'],reverse=int(pick['tangent_used'] and pick['direction_cos']<-.5)))
if not __debug__:raise RuntimeError()
for r in old:
    examine(r['block'],r['method'],int(r['id']))
    for k in ['explore_m','explore_s','total_s']:assert abs(records[-1][k]-float(r[k]))<.002
print('archive',len(records))
if '--history' in sys.argv:sys.exit()
for j,m in enumerate(methods[3:]):
    for i,b in enumerate(blocks,1):
        n=645000+j*5+i
        if (folder(n+10)/'episode_request.json').exists():n+=10
        examine(b,m,n)
for z in records:
    for key in records[-1]:z.setdefault(key,'')
save('comparison',records);save('dispatch',pools)
if tails:save('observations',tails)
fig,axes=plt.subplots(3,5,figsize=(16,10),layout='constrained',sharex='row',sharey='row')
for row,b in enumerate(['B0-R2','C1-R2','B1-R1']):
    for col,m in enumerate(methods):
        ax=axes[row,col]
        a,r=tracks[b,m]
        ax.plot(*a,color='#14668d',lw=1.8)
        ax.plot(*r,color='#d65f13',ls='--')
        ax.scatter(0,0,c='black',s=22,zorder=5)
        ax.scatter(a[0][-1],a[1][-1],c='#d65f13',marker='s',zorder=5)
        ax.set_aspect('equal',adjustable='box')
        ax.grid(alpha=.25)
        distance=next(z['explore_m'] for z in records if z['block']==b and z['method']==m)
        ax.set_title(f'{m}   {distance:.2f} m')
        if col==0:ax.set_ylabel(b+'   y (m)')
fig.supxlabel('Start-relative odometry x (m)     |     Black dot: start     Blue: exploration     Orange square: end     Dashed: return',fontsize=11)
fig.savefig(D/'trajectories.png',dpi=160)
