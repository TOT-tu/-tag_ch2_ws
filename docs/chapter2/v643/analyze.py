"""Run python3 -B analyze.py with the two immutable pilot archives in HOME."""
from pathlib import Path
import re, json, csv, math, hashlib
import numpy as np
from collections import Counter
D=Path(__file__).resolve().parent
if not __debug__:raise RuntimeError('assertions required')
inputs=[]
def digest(e):
    root=e.parents[2]
    manifest=root/'readfinal'/(root.name+'.sha256')
    hashes={row[66:]:row[:64] for row in manifest.read_text().splitlines()}
    for f in sorted(e.rglob('*')):
        if not f.is_file():continue
        key=str(f.relative_to(root.parent))
        assert hashes[key]==hashlib.sha256(f.read_bytes()).hexdigest(),key
        inputs.append(key)
def read(p):return json.loads(p.read_bytes())
def rows(p):return [json.loads(l) for l in p.read_text().splitlines()]
def save(f,a):
    assert a
    with (D/(f+'.csv')).open('w') as h:
        w=csv.DictWriter(h,list(dict.fromkeys(k for x in a for k in x)),lineterminator='\n')
        w.writeheader()
        for x in a:w.writerow({k:round(float(v),6) if isinstance(v,(float,np.floating)) else v for k,v in x.items()})
def reason(x):
    if 'within_m' in x:return 'near'
    if 'global costmap' in x or 'local costmap' in x:return 'blocked'
    if 'UNVERIFIED' in x or 'STALE' in x:return 'grid'
    if 'POLICY_PREEMPTION' in x or 'STABLE_REPLACEMENT' in x:return 'replacement'
    raise ValueError(x)
snapshots={};steps=[]; sums=[]; matrices=[]; pools=[]; tracks={}; endpoint=[]
def episode(b,n,kind):
    j=kind=='J'
    e=Path.home()/('TAG_CH2_V641' if j else 'TAG_CH2_V642')/'runs'/str(n)/'episode'
    digest(e)
    r=read(e/'episode_request.json')
    assert r['engineering_pilot'] and r['start_alias']==b[:2] and r['repetition']==int(b[-1])
    assert r['configuration']['max_candidates']==r['configuration']['planning_horizon']==4
    assert r['algorithm_id']==('FULL_PLANCOST_DA_DIRECTION_V1' if j else 'ORIGINAL_MRTSP')
    assert read(e/'gazebo_seed_check.json')['seed']==r['seed_recorded']
    pars=read(e/'prestart_parameter_readback.json')['parameter_results']
    actual={x['name']:x['actual_value'] for x in pars['/tag_ch2_online_decision_node' if j else '/frontier_explorer']}
    assert [actual[k] for k in (['max_candidates','planning_horizon'] if j else ['dp_solver_candidate_limit','dp_planning_horizon'])]==[4,4]
    assert all(x['status']=='PASS' for v in pars.values() for x in v)
    met=read(e/'metrics/episode_interval_metrics.json')
    ev=rows(e/'metrics/episode_boundary_events.jsonl')
    assert met['measurement_status']=='PASS' and [x['event'] for x in ev]==['EXPLORATION_STARTED','FRONTIER_EXHAUSTED','RETURN_SUCCEEDED']
    assert all(x['episode_id']==r['episode_id'] for x in ev)
    nav=e/'nav_diagnostic'
    od=[x for x in rows(nav/'odom_pose.jsonl') if x['record_validity']=='VALID']
    assert all(x['frame_id']=='odom' and x['episode_id']==r['episode_id'] for x in od)
    t,u,x,y=np.array([[z['header_stamp_ns'],z['receive_monotonic_ns'],z['payload']['position']['x'],z['payload']['position']['y']] for z in od]).T
    assert min(np.diff(t))>=0 and min(np.diff(u))>0
    s=np.r_[0,np.cumsum(np.hypot(np.diff(x),np.diff(y)))]
    start,end=[v['sim_time_ns'] for v in ev[:2]]
    assert t[0]<=start<end<=t[-1]
    a,h=np.interp([start,end],t,u)
    def dist(k):return np.interp(k,u,s)
    def xy(k):return np.array([np.interp(k,u,z) for z in (x,y)])
    log=(e/'frontier_explorer.log').read_text()
    alg=(e/'tag_ch2_online.log').read_text() if j else ''
    phase={}; goals={}; ends={}; ticks={}; requests={}
    for line in (log+'\n'+alg).splitlines():
        if 'CH2_TIMING phase=' not in line:continue
        z=dict(re.findall(r'(\w+)=([^ ]+)',line.split('CH2_TIMING ')[1]))
        key=z['phase']; did=int(z.get('decision',0)); i=int(z.get('dispatch',0))
        if key=='goal_response':
            assert z['accepted']=='1'
            goals[i]=int(z['ns']); ticks[i]=did
        if key=='terminal':ends[i]=int(z['ns'])
        if key=='request':requests[did]=int(z['ns'])
        if key=='matrix':
            assert did not in phase
            phase[did]=(int(z['ns']),int(z['end_ns']))
    grid=re.findall(r'phase=dispatch .*?decision=(\d+) .*? x=([-+\de.]+) y=([-+\de.]+)',log)
    reasons={int(i):v for i,v in re.findall(r'PREEMPTION_EVALUATED dispatch_id=(\d+) .*?cancel_reason=(.*)',log)}
    accepted={int(i):v for i,v in re.findall(r'dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=(\w+)',log)}
    terms={int(i):(v,int(k)) for i,k,v in re.findall(r'dispatch_id=(\d+) NavigateToPose terminal_status=(\d+) goal_uuid=(\w+)',log)}
    assert accepted=={i:v for i,(v,k) in terms.items()} and goals.keys()==ends.keys()==accepted.keys()
    assert len(set(accepted.values()))==len(accepted) and set(reasons)=={i for i,(v,k) in terms.items() if k==5}
    assert len(grid)==len(goals)-1 and terms[len(goals)][1]==4
    base=dict(block=b,method=kind,run=n)
    for line in log.splitlines():
        if '_ENDPOINTS map=' not in line:continue
        m,g,c,f=map(int,re.search(r'map=(\d+) global=(\d+) invalid=\d+ clusters=(\d+) excluded=(\d+)',line).groups())
        pts=re.findall(r'new_xy=([-+\de.]+),([-+\de.]+)',line)
        endpoint.append(dict(**base,map=m,global_gen=g,clusters=c,eligible=c-f,logged=len(pts),points=' '.join(','.join(v) for v in pts)))
    counts=Counter(); seg=[]; paths=[]
    for i,(d,gx,gy) in enumerate(grid,1):
        l=goals[i];q=ends[i];w=goals[i+1] if i<len(grid) else h
        assert ticks[i]==int(d) and l<q<=goals[i+1]
        tag=reason(reasons[i]) if i in reasons else str(terms[i][1])
        counts[tag]+=1
        near=re.search(r'distance=([0-9.]+) m',reasons.get(i,''))
        startxy=xy(l);stopxy=xy(q)
        idx=(u>l)&(u<q)
        path=np.vstack([startxy,np.c_[x[idx],y[idx]],stopxy]);paths.append(path)
        v=dict(**base,step=i,decision=int(d),trigger=tag,terminal=terms[i][1],near_m=float(near[1]) if near else None,
            gx=float(gx),gy=float(gy),x0=startxy[0],y0=startxy[1],x1=stopxy[0],y1=stopxy[1],
            sim_start=(np.interp(l,u,t)-start)/1e9,sim_end=(np.interp(q,u,t)-start)/1e9,
            active_m=dist(q)-dist(l),chord_m=np.linalg.norm(stopxy-startxy),after_m=dist(w)-dist(q),next_ms=(w-q)/1e6 if i<len(grid) else None,
            skips=len(re.findall(r'PREEMPTION_SKIPPED_NO_STABLE_REPLACEMENT dispatch_id='+str(i)+' ',log)))
        if j:
            z=read(e/f'decision_{d}_traces.json')
            pool=z['candidate_pool_pre_truncation']['valid_candidates']
            frozen=z['frozen_candidates']; fid=z['selected_sequence'][0]
            pick,=[f for f in frozen if f['candidate_id']==fid]
            assert math.dist((float(gx),float(gy)),(pick['x'],pick['y']))<.0002
            assert z["decision_id"]==int(d) and z["configured_horizon"]==4
            assert len(frozen)==min(4,len(pool))
            for f in pool:
                assert abs(f['prefilter_score']-f['euclidean_distance_m'])<1e-6
                assert f['admitted_to_pool']==(f['prefilter_rank']<=4)
                pools.append(dict(**base,step=i,decision=d,rank=f['prefilter_rank'],chosen=f['pooled_candidate_id']==fid,
                    size=f['frontier_size'],x=f['representative_position']['x'],y=f['representative_position']['y'],distance=f['prefilter_score']))
            score={f['first']:f['fixed_first_cost'] for f in z['first_goal_scores'] if f['fixed_first_cost'] is not None}
            v.update(valid=len(pool),selected_rank=next(f['prefilter_rank'] for f in pool if f['pooled_candidate_id']==fid),
                     cost=score[fid],minimum=min(score.values()),matrix_ms=(phase[int(d)][1]-phase[int(d)][0])/1e6)
        steps.append(v);seg.append(v)
    tracks[b,kind]=paths
    mm=[]
    for d,(l,q) in phase.items():
        assert a<=l<=q<=h and requests[d]<=l
        overlap=sum(max(0,min(q,ends[i])-max(l,g)) for i,g in goals.items())
        mm.append(dict(**base,decision=d,selected=d in ticks.values(),duration_ms=(q-l)/1e6,overlap_ms=overlap/1e6,travel_m=dist(q)-dist(l)))
    matrices.extend(mm)
    lead=dist(goals[1])-dist(a)
    total=met['explore_distance_m']
    err=total-(dist(h)-dist(a))
    sums.append(dict(**base,seed=r['seed_recorded'],steps=len(seg),cancel=sum(v['terminal']==5 for v in seg),
        **{k:counts[k] for k in ('near','blocked','grid','replacement','4','6')},skip=sum(v['skips'] for v in seg),
        active=sum(v['active_m'] for v in seg),lead=lead,gaps=sum(v['after_m'] for v in seg),residual=err,total=total,
        handoff_ms=np.median([v['next_ms'] for v in seg[:-1]]),matrices=len(mm),overlap_ms=sum(v['overlap_ms'] for v in mm),
        matrix_m=sum(v['travel_m'] for v in mm),matrix_s=sum(v['duration_ms'] for v in mm)/1000,
        truncated=sum(v.get('valid',0)>4 for v in seg),skipped_valid=log.count('PREEMPTION_SKIPPED_ACTIVE_GOAL_VALID')))
    def stamp(line):
        return int(re.search(r'\[(\d+\.\d+)\]',line)[1].replace('.',''))
    lines=log.splitlines()
    for v in seg:
        i=v['step'];d=v['decision'];l=goals[i];q=ends[i]
        term,=[stamp(line) for line in lines if f'phase=terminal dispatch={i} ' in line]
        def instant(line):return ends[i]+stamp(line)-term
        skipped=[instant(line) for line in lines if f'PREEMPTION_SKIPPED_NO_STABLE_REPLACEMENT dispatch_id={i} ' in line]
        cancels=[instant(line) for line in lines if f'PREEMPTION_EVALUATED dispatch_id={i} ' in line]
        assert len(cancels)==int(v['terminal']==5)
        if cancels:
            c,=cancels
            assert l<=c<=q
            v.update(cancel_terminal_ms=(q-c)/1e6,cancel_m=dist(q)-dist(c))
        if skipped:
            assert l<=min(skipped)<=q
            v.update(first_skip_to_term_m=dist(q)-dist(min(skipped)),first_skip_to_term_s=(q-min(skipped))/1e9)
        pat=rf'phase=request .*decision={d} ' if j else rf'phase=goal_send .*dispatch={i} '
        index,=[k for k,line in enumerate(lines) if re.search(pat,line)]
        snap=next((line for line in reversed(lines[:index]) if '_ENDPOINTS map=' in line),None)
        if snap:
            age=(stamp(lines[index])-stamp(snap))/1e6
            pts=[tuple(map(float,p)) for p in re.findall(r'new_xy=([-+\de.]+),([-+\de.]+)',snap)]
            count,exc=map(int,re.search(r'clusters=(\d+) excluded=(\d+)',snap).groups())
            v.update(snapshot_age_ms=age,endpoint_n=count-exc,logged_n=len(pts))
            if age<=50 and len(pts)==count-exc and any(math.dist(p,(v['gx'],v['gy']))<.001 for p in pts):
                snapshots[b,kind,i]=pts
        if j:
            z=read(e/f'decision_{d}_traces.json')
            opts=[f for f in z['first_goal_scores'] if f['fixed_first_cost'] is not None]
            best=min(opts,key=lambda f:f['fixed_first_cost'])
            v.update(min_id=best['first'],choice=z['selected_sequence'][0],min_guarded=best['reverse_excluded'],
                     premium_pct=100*(v['cost']/v['minimum']-1) if v['minimum'] else None)
            win=next(f for f in opts if f['first']==v['choice'])
            assert not win['reverse_excluded'] and win['combined_score']>=max(f['combined_score'] for f in opts if not f['reverse_excluded'] and f['combined_score'] is not None)-1e-5
            for k in ('direction_cos','distance_advantage_m','combined_score'):
                v['win_'+k]=win[k];v['min_'+k]=best[k]
            for f in z['frozen_candidates']:
                if f['candidate_id']==best['first']:v.update(min_x=f['x'],min_y=f['y'])
    assert abs(err)<.005 and all(l<=q for l,q in phase.values())
    assert not j or (set(ticks.values())-{0}<=set(phase) and len(requests)>=len(phase))

for r in csv.DictReader((D.parent/'v642/comparison.csv').open()):
    if r['method'] in ('O4','J4'):episode(r['block'],int(r['id']),r['method'][0])
for f,v in zip(['steps','summary','matrix_windows','pool','endpoints'],[steps,sums,matrices,pools,endpoint]):save(f,v)

# Only compare endpoint neighborhoods, never infer an unlogged O retained set.
def match(left,right,tol):
    owner={}
    def visit(i,seen):
        for k,p in enumerate(right):
            if k in seen or math.dist(left[i],p)>tol:continue
            seen.add(k)
            if k not in owner or visit(owner[k],seen):
                owner[k]=i
                return True
        return False
    return sum(visit(i,set()) for i in range(len(left)))
assert match([(0,0),(.1,0)],[(0,0)],.25)==1
assert match([(0,0),(.1,0)],[(0,0),(-.2,0)],.25)==2
pairs=[];chunks=[]
blocks=list(dict.fromkeys(v['block'] for v in sums))
def get(b,m):return [v for v in steps if v['block']==b and v['method']==m]
for b in blocks:
    assert len({v['seed'] for v in sums if v['block']==b})==1
    for o,j in zip(get(b,'O'),get(b,'J')):
        i=o['step']
        entry=dict(block=b,step=i,start_gap_odom=math.hypot(o['x0']-j['x0'],o['y0']-j['y0']),
                   target_gap_map=math.hypot(o['gx']-j['gx'],o['gy']-j['gy']))
        pts=snapshots.get((b,'O',i))
        jall=[(p['x'],p['y']) for p in pools if p['block']==b and p['step']==i]
        top=jall[:4]
        assert [p['rank'] for p in pools if p['block']==b and p['step']==i]==list(range(1,len(jall)+1))
        entry.update(J_valid=len(jall),O_endpoint_est=o['endpoint_n'],O_complete=bool(pts),
            O_goal_to_J4=min(math.dist((o['gx'],o['gy']),p) for p in top))
        if pts:
            entry.update(J_goal_to_O=min(math.dist((j['gx'],j['gy']),p) for p in pts))
            for cm in (10,25,50):
                entry['shared_all_'+str(cm)]=match(pts,jall,cm/100)
                entry['shared_top_'+str(cm)]=match(pts,top,cm/100)
        pairs.append(entry)
    # Milestones are observed positions, not assumed equivalent opportunities.
    if b not in ('B0-R2','C1-R2'):continue
    cuts=[(1,1),(8,6),(9,9)] if b=='B0-R2' else [(1,1),(3,4),(5,6)]
    last=[0,0]
    for k,cut in enumerate(cuts):
        rec=dict(block=b,stage=k+1)
        for t,m in enumerate(('O','J')):
            seq=get(b,m)[last[t]:cut[t]]
            rec[m+'_steps']=f"{last[t]+1}..{cut[t]}"
            rec[m]=sum(v['active_m']+v['after_m'] for v in seq)
        rec['J_minus_O']=rec['J']-rec['O']
        chunks.append(rec);last=cut
    assert list(last)==[len(get(b,m)) for m in 'OJ']
save('overlap',pairs);save('stages',chunks)
assert len(sums)==10 and len(steps)==89 and len(matrices)==56
for k in sums:
    assert abs(k['active']+k['lead']+k['gaps']+k['residual']-k['total'])<1e-6
    assert k['overlap_ms']==0
assert all(w['trigger']!='6' or w['terminal']==6 for w in steps)
for b in blocks:
    for m in 'OJ':
        v=get(b,m)
        print(b,m,len(v),sum(x.get('cost',0)>x.get('minimum',0) for x in v),
              sum(x.get('min_guarded',False) for x in v),sum(x.get('first_skip_to_term_m',0) for x in v))
print("Verified files",len(inputs),"episodes",len(sums),"dispatches",len(steps),"matrix windows",len(matrices))
