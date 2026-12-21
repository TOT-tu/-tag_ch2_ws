"""Secondary motion sensitivity. No extrapolation or gap-filling."""
from analyze import *
import bisect
runs=list(csv.DictReader((OUT/'episodes.csv').open()))
motion=[]; failures=[]; positions=[]
for row in runs:
    n=int(row['id'])
    p=Path(row_for(n-635000)['evidence_path'])/'episode'
    obs=[json.loads(l) for l in (p/'nav_diagnostic/odom_pose.jsonl').read_text().splitlines()]
    assert all(x['frame_id']=='odom' and x['record_validity']=='VALID' for x in obs)
    if row['status']=='HOLD':continue
    stamps=[x['header_stamp_ns']/1e9 for x in obs]
    assert stamps==sorted(stamps)
    ev=list(map(json.loads,(p/'metrics/episode_boundary_events.jsonl').read_text().splitlines()))
    a=ev[0]['sim_time_ns']/1e9
    b=ev[1]['sim_time_ns']/1e9 if len(ev)>1 else stamps[-1]
    c=ev[-1]['sim_time_ns']/1e9 if len(ev)>1 else stamps[-1]
    if row['block'] in ('B0-R1','C2-R1'):
        for t,x in zip(stamps,obs):
            if a<=t<=c:
                positions.append(dict(id=n,block=row['block'],method=row['method'],phase='explore' if t<=b else 'return',
                                  t_s=t-a,x=x['payload']['position']['x'],y=x['payload']['position']['y']))
    if row['status']!='SUCCESS':
        log=(p/'benchmark.log').read_text()
        goals=re.findall(r'Begin navigating from current location .*? to \(([^)]+)\)',log)
        last=max([len(list(g)) for _,g in itertools.groupby(goals)],default=0)
        failures.append(dict(id=n,status=row['status'],method=row['method'],block=row['block'],goals=row['goals'],
                     no_progress=row['no_progress'],queries=row['queries'],last_xy=goals[-1] if goals else None,
                     longest_same_xy=last,logged_goals=len(goals)))
        continue
    for hz in (2,5):
        ts=[a+i/hz for i in range(math.floor((b-a)*hz)+1)]
        if b-ts[-1]>.01:ts.append(b)
        ix=[]
        for t in ts:
            j=bisect.bisect_left(stamps,t)
            ix.append(min([max(j-1,0),min(j,len(stamps)-1)],key=lambda k:abs(stamps[k]-t)))
        gap=max(abs(t-stamps[j]) for t,j in zip(ts,ix))
        vals=[obs[j]['payload']['yaw_rad'] for j in ix]
        angle=sum(abs(math.remainder(u-v,math.tau)) for u,v in zip(vals,vals[1:]))
        valid=gap<=.15 and all(stamps[j]-stamps[i]<=1/hz+.25 for i,j in zip(ix,ix[1:]))
        motion.append(dict(id=n,block=row['block'],method=row['method'],hz=hz,gap_s=gap,angle_rad=angle if valid else None,
                  rad_per_m=angle/float(row['explore_distance_m']) if valid else None))
write('turns',motion)
write('failures',failures)
for hz in [2,5]:
    for m in 'OPAD':
        s={(r['block'],r['method']):r['rad_per_m'] for r in motion if r['hz']==hz and r['rad_per_m']!=None}
        v=[s[k,'J']-s[k,m] for k,t in s if t=='J' and (k,m) in s]
        print(hz,m,len(v),st.median(v) if v else None,sum(z<0 for z in v))
