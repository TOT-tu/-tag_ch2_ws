"""V6.37 offline review. No simulation or writes to inputs."""
import csv, json, re, math, itertools, statistics as st
from pathlib import Path
from scripts.e2.formal_slot import row_for
from collections import Counter, defaultdict
from bisect import bisect_left

out=Path(__file__).resolve().parent
def rows(name):
    with (out.parent/'v636'/f'{name}.csv').open() as f:
        return list(csv.DictReader(f))

def save(name,rs):
    with (out/f'{name}.csv').open('w') as f:
        w=csv.DictWriter(f,fieldnames=list(dict.fromkeys(k for r in rs for k in r)),lineterminator='\n')
        w.writeheader()
        for r in rs:w.writerow({k:round(v,7) if type(v)==float else v for k,v in r.items()})

def records(p):
    with p.open() as f:
        for l in f:yield json.loads(l)

def xy(x):return float(x['x']),float(x['y'])
def kv(line):return dict(re.findall(r'(\w+)=([^ ]+)',line))
def length(a):return sum(math.dist(x,y) for x,y in zip(a,a[1:]))
def longest(a,tol):
    best=0
    for i,x in enumerate(a):
        j=i
        while j<len(a) and math.dist(x,a[j])<=tol:j+=1
        best=max(best,j-i)
    return best

def partition(odom,a,b,windows,threshold):
    # Time-weighted midpoint samples. Never infer planner work from a zero velocity.
    d=dict(move=0.,turn=0.,still_active=0.,still_gap=0.,unknown=0.)
    for x,y in zip(odom,odom[1:]):
        lo=max(x[0],a)
        hi=min(y[0],b)
        if hi<=lo:continue
        if y[0]-x[0]>=.25:
            d["unknown"]+=hi-lo
            continue
        if (x[2]+y[2])/2>=threshold:k='move'
        elif (x[3]+y[3])/2>=.1:k='turn'
        elif any(u<=(lo+hi)/2<v for u,v in windows):k='still_active'
        else:k='still_gap'
        d[k]+=hi-lo
    assert abs(sum(d.values())-(b-a))<1e-5
    return d

def revisit(od,l,h):
    # Arc over previously observed corridor, excluding the immediate launch neighborhood.
    old=[x[1] for x in od[:l] if math.dist(x[1],od[l][1])>.50]
    arc=0.
    for j in range(l,h):
        a,b=od[j][1],od[j+1][1]
        mid=((a[0]+b[0])/2,(a[1]+b[1])/2)
        if math.dist(mid,od[l][1])>.50 and any(math.dist(mid,p)<=.20 for p in old):
            arc+=math.dist(a,b)
    return arc

def inspect(r):
    n=int(r['id'])
    plan=row_for(n-635000)
    assert plan['method']==r['method'] and plan['block_id']==r['block']
    p=Path(plan['evidence_path'])/'episode'
    nav=p/'nav_diagnostic'
    log=(p/'frontier_explorer.log').read_text()
    assert re.search(r'"actual_value": false,[^{}]*"name": "frontier_suppression_enabled"',(p/'prestart_parameter_readback.json').read_text())
    accept=re.findall(r'dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=(\w+)',log)
    terms={u:s for s,u in re.findall(r'terminal_status=([456]) goal_uuid=(\w+)',log)}
    acts=defaultdict(dict)
    for x in records(nav/'navigate_status.jsonl'):
        acts[x['goal_uuid']].setdefault(x['event_type'],x['latest_clock_ns']/1e9)
    windows=[]
    for i,u in accept:
        end={'4':'SUCCEEDED','5':'CANCELED','6':'ABORTED'}[terms[u]]
        windows.append((acts[u]['EXECUTING'],acts[u][end]))
    assert len(terms)==len(accept)==int(r['goals']) and all(x<=y for x,y in windows)
    grids=[kv(x) for x in re.findall('phase=dispatch .*',log)]
    success=r['status']=='SUCCESS'
    assert len(grids)==len(accept)-int(success or r['status']=='HOLD')
    reasons=dict(re.findall(r'PREEMPTION_EVALUATED dispatch_id=(\d+) .*?cancel_reason=(.*)',log))
    od=[]
    for x in records(nav/'odom_pose.jsonl'):
        v=x['payload']; t=v['twist']
        assert x['frame_id']=='odom' and x['record_validity']=='VALID'
        od.append((x['header_stamp_ns']/1e9,xy(v['position']),math.hypot(t['linear_x'],t['linear_y']),abs(t['angular_z'])))
    times=[x[0] for x in od]
    assert times==sorted(times)
    def ix(t):
        i=bisect_left(times,t)
        j=min([max(i-1,0),min(i,len(times)-1)],key=lambda a:abs(times[a]-t))
        assert abs(times[j]-t)<.15,(n,t,times[j])
        return j
    base=dict(id=n,block=r['block'],method=r['method'],status=r['status'])
    series=[]; deviations=[]
    for idx,g in enumerate(grids):
        i,u=accept[idx]
        a,b=windows[idx]
        if k0:=int(g['decision']):
            assert re.search(fr'DECISION_ACCEPTED .*?decision={k0} .*?dispatch_id={i}\b',log)
        assert g['result']=='PASS' and abs(float(g['now_ns'])/1e9-a)<.5
        l,h=ix(a),ix(b)
        pos=[x[1] for x in od[l:h+1]]
        s=length(pos); net=math.dist(pos[0],pos[-1])
        reason=reasons.get(i,'')
        goal=xy(g)
        k=int(g['decision'])
        line=dict(**base,dispatch=int(i),uuid=u,decision=k,grid_ns=g['grid_ns'],x=goal[0],y=goal[1],
            local_cost=g.get('cost',g.get('local')),global_cost=g['global_cost'],start=a,end=b,terminal=terms[u],reason=reason,
            no_progress=int(reason=='FULL_NAVIGATION_NO_PROGRESS'),actual_m=s,net_m=net,
            origin_x=pos[0][0],origin_y=pos[0][1],end_x=pos[-1][0],end_y=pos[-1][1])
        if idx+1<len(grids):line['next_delta']=math.dist(goal,xy(grids[idx+1]))
        if k:
            d=json.loads((p/f'decision_{k}_traces.json').read_text())
            first=d['core_selected_first']
            f=next(z for z in d['frozen_candidates'] if z['candidate_id']==first)
            err=math.dist(xy(f),goal)
            targets=[v for v in d['solved_layer_first_targets'] if v['feasible_at_solved_horizon']]
            cur=next(v for v in targets if v['first']==first)
            best=min(targets,key=lambda v:v['fixed_first_cost'])
            gap=cur['fixed_first_cost']-best['fixed_first_cost']
            band=[v for v in targets if v['in_cost_band']]
            flip=r['method']=='J' and max(v['distance_advantage_m'] for v in band)-cur['distance_advantage_m']>.0003
            line.update(source=f['source_index'],adjustment_m=err,candidates=len(targets),band=len(band),
                selected=first,best=best['first'],excess=gap,above_min=int(gap>.0003),direction=int(flip),
                selected_direct=cur['direct_distance_m'],min_direct=best['direct_distance_m'],queries=d['submitted_q'])
            assert err<.0001
            alt=[v for v in targets if v['first']!=first]
            if alt:
                line['alternative_cost_pct']=100*(min(v['fixed_first_cost'] for v in alt)/cur['fixed_first_cost']-1)
            if r['method'] in 'JD':
                assert cur['combined_score']+.00003>=max(v['combined_score'] for v in band)
                line['cos_loss']=max(v['direction_cos'] for v in band)-cur['direction_cos']
                line['direction_strict_loss']=int(line['cos_loss']>.0003)
                line['direct_cos']=cur['direction_cos']
                line['best_cost_cos']=best['direction_cos']
            if r['method'] in 'JD' and (gap>.0003 or flip):
                # Compare incoming and departing chords up to 1 m along the trace.
                def chord(step,limit):
                    j=l; dist=0
                    while j!=limit and dist<1:
                        dist+=math.dist(od[j][1],od[j+step][1]);j+=step
                    return tuple(step*(x-y) for x,y in zip(od[j][1],od[l][1]))
                x,y=chord(-1,0),chord(1,h)
                deg=None
                if min(math.hypot(*x),math.hypot(*y))>=.3:
                    deg=math.degrees(math.acos(max(-1,min(1,sum(m*v for m,v in zip(x,y))/(math.hypot(*x)*math.hypot(*y))))))
                deviations.append(dict(**line,delta_first_m=cur['direct_distance_m']-best['direct_distance_m'],
                    overlap_m=revisit(od,l,h),local_angle_deg=deg,arc_minus_chord=s-net,extra_pct=100*gap/best['fixed_first_cost']))
        series.append(line)
    coords=list(map(xy,grids))
    np=[x for x in series if x['no_progress']]
    assert len(np)==int(r['no_progress'])
    summary=dict(**base,goals=len(series),np=len(np),longest_exact=longest(coords,1e-6),longest_5cm=longest(coords,.05),
        longest_20cm=longest(coords,.2),after_np=sum('next_delta' in x for x in np),
        repeat_np=sum(x.get('next_delta',99)<=.05 for x in np),release_count=log.count('TAG_CH2_BLOCK_RELEASE'),
        queries=r['queries'],explore_m=r['explore_distance_m'],explore_s=r['explore_time_s'])
    if success:
        navlog=(p/'benchmark.log').read_text()
        coords=re.findall(r'Begin navigating from current location \(([^)]+)\) to \(([^)]+)\)',navlog)
        assert len(coords)==len(accept)
        u,v=[tuple(map(float,x.split(','))) for x in coords[-1]]
        summary.update(return_map=math.dist(u,v),return_x=u[0],return_y=u[1])
        if r['method']=='J':
            pending=None
            durations=[]
            for ts,event in re.findall(r'\[(\d+\.\d+)\] .*?TAG_CH2 (decision requested;|DECISION_ACCEPTED|decision cancelled:)',log):
                if event=='decision requested;':
                    assert pending is None
                    pending=float(ts)
                else:
                    assert pending is not None and float(ts)>=pending
                    durations.append(float(ts)-pending)
                    pending=None
            assert pending is None and len(durations)==int(r['rounds'])
            summary.update(request_wall=sum(durations),rounds=len(durations),retries=len(durations)-len(grids))
        a,b,c=[v['sim_time_ns']/1e9 for v in records(p/'metrics/episode_boundary_events.jsonl')]
        ea,eb=od[ix(a)][1],od[ix(b)][1]
        summary.update(endpoint=math.dist(ea,eb),ret_m=float(r['return_distance_m']),ret=c-b,total=c-a)
        for th in [.02,.05,.1]:
            t=partition(od,a,b,windows[:-1],th)
            summary['move'+str(int(th*100))]=t['move']
            if th==.05:summary.update(t)
        assert abs(c-a-float(r['total_time_s']))<1e-5
    return summary,series,deviations

def main():
    summaries=[]; dispatch=[]; dev=[]
    for r in rows('episodes'):
        try:s,g,d=inspect(r)
        except Exception:
            print('Inspect',r['id']);raise
        summaries.append(s);dispatch+=g;dev+=d
    save('episodes',summaries);save('dispatch',dispatch);save('deviations',dev)
    print(len(summaries),len(dispatch),len(dev))
if __name__=='__main__':main()
