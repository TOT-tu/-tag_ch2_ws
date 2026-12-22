"""Read-only replay of the formal receipts and Corridor telemetry."""
import csv, json, math, re, sys, subprocess
from pathlib import Path
import numpy as np
from scipy import stats

D = Path(__file__).resolve().parent
sys.path.insert(0,str(D.parents[2]))
from docs.chapter2.v637.review import partition
R = Path(sys.argv[1]) if len(sys.argv)>1 else Path.home()/'TAG_CH2_V650/runs'

def save(name,rows):
    with (D/(name+'.csv')).open('w') as f:
        w=csv.DictWriter(f,fieldnames=list(dict.fromkeys(k for r in rows for k in r)),lineterminator='\n')
        w.writeheader()
        for r in rows:
            w.writerow({k:json.dumps(v,ensure_ascii=False) if isinstance(v,(dict,list)) else v for k,v in r.items()})

def lines(p):
    return [json.loads(l) for l in p.read_text().splitlines()]

def commit(s):
    return subprocess.check_output(['git','rev-parse',s],cwd=D,text=True).strip()

versions={k:commit(s) for k,s in zip(['base','a0','a','b','c','d','e','f','g'],
          '66402be 2e18495 3dfb6a0 ea74c40 dcbf30d 9b45587 3541721 4fb8646 d85aaaa'.split())}

def version(q):
    i=q['run_id']-650000
    if q['scene']=='corridor':
        return 'e' if i<=8 else 'f' if i<=29 else 'g'
    return 'base' if i==1 else 'a' if i<=4 else 'b' if i==104 or i<=20 else 'c' if i<=26 else 'd' if i<=58 else 'e'

allrows=[]
for p in sorted(R.glob('*/receipt.json')):
    r=json.loads(p.read_text())
    q=r['request']
    i=q['run_id']
    assert int(p.parent.name)==i
    v=version(q)
    reconcile={650001:'a0',650004:'b',650020:'c',650026:'d',650058:'e',650008:'f',650029:'g'}.get(i,v)
    allrows.append(dict(**q,launch=v,sha=versions[v],receipt_version=reconcile,
                        **{k:x for k,x in r.items() if k not in ('request','sha')},receipt=r))
rows=[r for r in allrows if r['state']=='RECORDED']
cold=[r for r in allrows if r['state']=='COLD']
assert len(rows)==96 and {r['slot'] for r in rows}==set(range(650001,650097))
assert all(r['starts']==1 for r in rows) and len(cold)==2
for c in cold:
    m,=[r for r in rows if r['slot']==c['slot']]
    assert c['starts']==0 and m['run_id']==c['slot']+100
    assert all(c[k]==m[k] for k in ('block','start','seed','method','order'))
    c['recovery']=m['run_id']
save('runs',[{k:v for k,v in r.items() if k!='receipt'} for r in allrows])
(D/'archive.json').write_text(json.dumps(dict(versions=versions,records=allrows),ensure_ascii=False,indent=2)+'\n')
fields='explore_distance_m explore_time_s return_time_s total_time_s large90 reverse120'.split()
def summary(x):
    if not x:return dict(n=0)
    a,b,c=np.percentile(x,[25,50,75])
    return dict(n=len(x),mean=np.mean(x),sd=np.std(x,ddof=1),median=b,q1=a,q3=c,iqr=c-a)

def test(x):
    # Exact conditional sign randomization, average tied ranks, discard zeros.
    y=np.round(x,9)
    y=y[y!=0]
    ranks=np.rint(2*stats.rankdata(abs(y))).astype(int)
    w=int(ranks[y>0].sum()); t=int(ranks.sum())
    counts=[1]
    for k in ranks:
        counts.extend([0]*k)
        for i in range(len(counts)-1,k-1,-1):
            counts[i]+=counts[i-k]
    p=min(1,2*sum(counts[:min(w,t-w)+1])/2**len(y))
    margin=stats.t.ppf(.975,len(x)-1)*stats.sem(x)
    return dict(**summary(x),lo=np.mean(x)-margin,hi=np.mean(x)+margin,positive=sum(y>0),
                negative=sum(y<0),zero=len(x)-len(y),W=min(w,t-w)/2,p=p,rb=(2*w-t)/t if t else None)

pairs=[];rates=[];desc=[];tests=[]
for block in sorted({r['block'] for r in rows}):
    group={r['method']:r for r in rows if r['block']==block}
    assert len(group)==4 and len({r['seed'] for r in group.values()})==1
    j,o=group['JDA'],group['O12']
    assert j['endpoint']==o['endpoint']=='PASS'
    pairs.append(dict(block=block,scene=j['scene'],start=j['start'],seed=j['seed'],J=j['run_id'],O=o['run_id'],
                      **{k:j[k]-o[k] for k in fields}))
save('pairs',pairs)
for scene in ['bookstore','corridor','all']:
    for method in ['O12','JDA','ME','WFD']:
        g=[r for r in rows if r['method']==method and scene in ('all',r['scene'])]
        ok=[r for r in g if r['endpoint']=='PASS']
        h=dict(scene=scene,method=method)
        z=dict(success=len(ok),first=sum(r['first_return'] for r in g),
               reg20=sum(r['registration']['status']=='PASS' for r in g),
               reg15=sum(r['sensitivity']=='PASS' for r in g),
               timeout=sum(r['reason']=='WALL_TIMEOUT' for r in g),
               limit=sum(r['reason']=='NAV_SUBMISSION_LIMIT' for r in g),
               blacklist=sum(r['blacklisted'] for r in g))
        rates.append(dict(**h,n=len(g),**z,**{k+'_rate':v/len(g) for k,v in z.items()}))
        for k in fields:
            desc.append(dict(**h,metric=k,**summary([r[k] for r in ok])))
    family=[]
    for k in fields:
        x=[r[k] for r in pairs if scene in ('all',r['scene'])]
        family.append(dict(scene=scene,metric=k,**test(x)))
    adjusted=0
    for i,r in enumerate(sorted(family,key=lambda r:r['p'])):
        adjusted=max(adjusted,min(1,(len(family)-i)*r['p']))
        r['holm']=adjusted
    tests.extend(family)
save('rates',rates);save('descriptive',desc);save('tests',tests)

audit=[]
for r in rows:
    if r['launch']!='g':continue
    log=lines(R/str(r['run_id'])/'episode/timeline.jsonl')
    start,=[i for i,e in enumerate(log) if e['kind']=='START_ATTEMPT']
    log=log[start+1:]
    pose=[e for e in log if e['kind']=='POSE_SAMPLE' and r['method']=='WFD']
    returns=[]
    if r['method'] in ('ME','WFD') and r['return_attempts']:
        if r['method']=='WFD':
            end,=[i for i,e in enumerate(log) if e['kind']=='WFD_SELECTION' and e['state']=='EMPTY_VALID']
            log=log[end+1:]
        returns=[e['status'] for e in log if e['kind']=='RESULT']
        assert len(returns)==r['return_attempts']
    audit.append(dict(run=r['run_id'],method=r['method'],returns=returns,canceled=returns.count(5),
                      samples=len(pose),map5=sum(e['map_receive_age_s']>=5 for e in pose),
                      tf1=sum(abs(e['age_ns'])>=1e9 for e in pose),
                      max_map=max((e['map_receive_age_s'] for e in pose),default=None),
                      max_tf=max((abs(e['age_ns'])/1e9 for e in pose),default=None)))
assert len(audit)==36
save('v650g',audit)

def details(i):
    e=R/str(i)/'episode'
    r=next(x for x in rows if x['run_id']==i)
    log=(e/'explorer.log').read_text()
    a,b=[x['sim_time_ns']/1e9 for x in lines(e/'metrics/episode_boundary_events.jsonl')[:2]]
    od=[]
    for x in lines(e/'nav_diagnostic/odom_pose.jsonl'):
        t=x['payload']['twist']
        od.append((x['header_stamp_ns']/1e9,None,math.hypot(t['linear_x'],t['linear_y']),abs(t['angular_z'])))
    windows={}
    for x in lines(e/'nav_diagnostic/navigate_status.jsonl'):
        uid=x['goal_uuid']
        w=windows.setdefault(uid,{})
        w.setdefault(x['event_type'],x['latest_clock_ns']/1e9)
    spans={}
    for uid,w in windows.items():
        end,=[w[k] for k in ('SUCCEEDED','CANCELED','ABORTED') if k in w]
        spans[uid]=(w['EXECUTING'],end)
    d=partition(od,a,b,spans.values(),.02)
    assert abs(b-a-r['explore_time_s'])<1e-5
    d.update(dispatch=log.count('Frontier goal accepted'),attempts=r['return_attempts'],
             turns=r['large90'],reverse=r['reverse120'])
    assert d['dispatch']==r['actions']-r['return_attempts'],(i,d,r['actions'])
    if r['method']=='O12':
        d['sent']=log.count('Sending frontier goal (mrtsp)')
        d['endpoint_rounds']=log.count('MRTSP_ENDPOINTS')
        return d
    trace=[json.loads(p.read_text()) for p in e.glob('decision_*_traces.json')]
    req,rx={},{}
    for phase,k,t in re.findall(r'CH2_TIMING phase=(request|result_rx) .*?decision=(\d+) ns=(\d+)',log):
        (req if phase=='request' else rx)[k]=int(t)
    times=[(rx[k]-req[k])/1e9 for k in sorted(req.keys() & rx.keys())]
    mat=[(int(v)-int(u))/1e9 for u,v in re.findall(r'phase=matrix .*? ns=(\d+) end_ns=(\d+)',(e/'online.log').read_text())]
    wall=[float(x) for x in re.findall(r'\[([0-9.]+)\].*?Published episode boundary event:',log)]
    elapsed=wall[1]-wall[0]
    ids=dict(re.findall(r'dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=(\w+)',log))
    stalled=re.findall(r'NO_PROGRESS_MEMORY dispatch_id=(\d+)',log)
    active=0
    for k in stalled:
        uid=ids[k]
        assert 'CANCELED' in windows[uid]
        u,v=spans[uid]
        active+=partition(od,u,v,[spans[uid]],.02)['still_active']
    d.update(requests=len(req),responses=len(times),traces=len(trace),
             queries=max(x['episode_cumulative_query_count'] for x in trace),
             wall=elapsed,matched_s=sum(times),max_s=max(times),max_pct=100*max(times)/elapsed,
             matched_pct=100*sum(times)/elapsed,matrix_s=sum(mat),matrix_pct=100*sum(mat)/elapsed,
             no_progress=len(stalled),stall_still=active)
    return d

corr=[]
for p in pairs:
    if p['scene']!='corridor':continue
    j,o=details(p['J']),details(p['O'])
    corr.append(dict(**p,**{'J_'+k:v for k,v in j.items()},**{'O_'+k:v for k,v in o.items()},
                     **{'delta_'+k:j[k]-o[k] for k in ['move','turn','still_active','still_gap','unknown']}))
save('corridor',corr)

# Independent strict >90 check against the preregistered inclusive detector.
def strict_counts(xy):
    s=np.r_[0,np.cumsum(np.linalg.norm(np.diff(xy,axis=0),axis=1))]
    keep=np.r_[True,np.diff(s)>0]
    s,xy=s[keep],xy[keep]
    k=np.arange(.75,s[-1]-.75+1e-8,.05)
    def points(t):
        return np.stack([np.interp(t,s,z) for z in xy.T],axis=1)
    u,v=points(k)-points(k-.75),points(k+.75)-points(k)
    mask=(np.linalg.norm(u,axis=1)>=.1)&(np.linalg.norm(v,axis=1)>=.1)
    angles=np.degrees(np.arctan2(abs(u[:,0]*v[:,1]-u[:,1]*v[:,0]),(u*v).sum(axis=1)))
    chosen=[]
    for a,t in sorted(zip(angles[mask],k[mask]),reverse=True):
        if a>90 and all(abs(t-z)>=1-1e-8 for _,z in chosen):
            chosen.append((a,t))
    return len(chosen),sum(a>120 for a,_ in chosen)

for r in rows:
    if r['endpoint']!='PASS':continue
    e=R/str(r['run_id'])/'episode'
    a,b=[x['sim_time_ns'] for x in lines(e/'metrics/episode_boundary_events.jsonl')[:2]]
    xy=np.array([[x['payload']['position'][k] for k in 'xy'] for x in lines(e/'nav_diagnostic/odom_pose.jsonl')
                  if a<=x['header_stamp_ns']<=b])
    assert strict_counts(xy)==(r['large90'],r['reverse120']),r['run_id']
for t in tests:
    x=np.round([r[t['metric']] for r in pairs if t['scene'] in ('all',r['scene'])],9)
    if len(x)==12:
        ranks=stats.rankdata(abs(x[x!=0]))
        sums=np.array([0.])
        for v in ranks:sums=np.concatenate((sums+v,sums-v))
        assert np.mean(abs(sums)>=abs(np.sign(x[x!=0])@ranks))==t['p']
    elif len(set(abs(x)))==len(x) and 0 not in x:
        assert stats.wilcoxon(x,mode='exact').pvalue==t['p']
print('PASS',len(rows),len(cold),len(pairs),len(corr),len(audit))
