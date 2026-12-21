"""Fixed-input offline alternatives only. PYTHONPATH=. python3 -B docs/chapter2/v638/replay.py"""
import csv,json,math,re,statistics as st,itertools
from collections import Counter,defaultdict
from pathlib import Path
from scripts.e2.formal_slot import row_for
D=Path(__file__).resolve().parent
def read(folder,file):
    with (D.parent/folder/(file+'.csv')).open() as f:return list(csv.DictReader(f))
def write(name,rows):
    with (D/(name+'.csv')).open('w') as f:
        w=csv.DictWriter(f,fieldnames=list(dict.fromkeys(k for x in rows for k in x)),lineterminator='\n')
        w.writeheader()
        for x in rows:w.writerow({k:round(v,7) if isinstance(v,float) else v for k,v in x.items()})
def root(n):return Path(row_for(int(n)-635000)['evidence_path'])/'episode'
def xy(x):return float(x['x']),float(x['y'])
def path_costs(E,keep,h=3):
    for k in range(min(h,len(keep)),0,-1):
        costs={}
        for seq in itertools.permutations(keep,k):
            c=sum(E[i,j] for i,j in zip((0,)+seq,seq))
            if math.isfinite(c):costs[seq[0]]=min(costs.get(seq[0],math.inf),c)
        if costs:return k,costs
    return 0,{}
def matrix(x):
    d=json.loads((root(x['id'])/f"decision_{x['decision']}_traces.json").read_text())
    points={z['candidate_id']:xy(z) for z in d['frozen_candidates']}
    m=len(points)
    assert d['resolved_relation_count']==m*m==len(d['query_trace']) and m>0
    E={};L={}
    for q,b in zip(d['query_trace'],d['query_diagnostics']):
        assert q['submitted'] and b['action_terminal_confirmed']
        ij=q['source'],q['target']
        if b['status_name']=='NO_VALID_PATH':
            assert b['planner_error_code']==208
            E[ij]=L[ij]=math.inf
        else:
            assert b['status_name']=='SUCCESS'
            E[ij]=q['cost_after'];L[ij]=q['physical_path_length_m']
    assert len(E)==m*m
    return d,E,L,points

def scores(d,E,L,points,keep,h=3):
    k,C=path_costs(E,keep,h)
    a,b=xy(d['robot_position'])
    cos={};da={}
    for i in C:
        x,y=points[i]
        cos[i]=math.cos(math.atan2(y-b,x-a)-d['motion_heading_rad']) if d['motion_heading_valid'] and math.hypot(x-a,y-b)>1e-12 else 0.
        v=[L[i,j] for j in keep if i!=j and math.isfinite(L[i,j])]
        da[i]=st.mean(v)-L[0,i] if v else 0.
    return k,C,cos,da

def choose(C,cos,da,L,mode):
    if not C:return None
    band={'P':0,'narrow':.05,'tight':.02}.get(mode,.10)
    S=[i for i in C if C[i]<=min(C.values())*(1+band)+1e-9]
    norm=max([1.]+[L[0,i] for i in S])
    def score(i):
        if mode=='P':return -C[i]
        if mode=='A':return da[i]/norm
        if mode=='D':return cos[i]
        return da[i]/norm+(.6 if mode=='strong' else .2)*cos[i]
    if mode=='guard':
        S=[i for i in S if cos[i]>=-.5] or S
    return min(S,key=lambda i:(-score(i),C[i],i))
modes='P A D J narrow tight strong guard'.split()

def rescore():
    ds=[x for x in read('v636','decisions') if x['enum_k']]
    table=[]; data={}
    for x in ds:
        d,E,L,p=matrix(x)
        data[x['id'],x['decision']]=d,E,L,p
        h,C,c,a=scores(d,E,L,p,p)
        assert h==int(x['enum_k'])
        actual=d['core_selected_first']
        r={k:x[k] for k in ['id','decision','method','dispatched','rejected','changed']}
        r.update(m=len(p),h=h,valid_heading=int(d['motion_heading_valid']),actual=actual,
            actual_cos=c[actual])
        for mode in modes:
            i=choose(C,c,a,L,mode)
            r[mode]=i;r[mode+'_reverse']=int(c[i]<-.5)
            r[mode+'_excess_pct']=100*(C[i]/min(C.values())-1)
            r[mode+'_leg']=L[0,i]
        r['match']=int(r[x['method']]==actual)
        r['avoidable']=int(any(c[i]>=-.5 and C[i]<=1.10*min(C.values()) for i in C))
        table.append(r)
    assert len(data)==len(table)==538
    print('mismatch',[(r['id'],r['decision'],r['method']) for r in table if not r['match']][:12])
    write('scores',table)
    dev=[]
    for x in read('v637','deviations'):
        if x['above_min']!='1':continue
        z,=[r for r in table if r['id']==x['id'] and r['decision']==x['decision']]
        dev.append(dict(**z,angle=x['local_angle_deg'],overlap=x['overlap_m'],actual_reverse=int(float(x['local_angle_deg'] or 0)>120)))
    write('turns',dev)
    stats=[]
    for name,sub in [('all',table),('heading',[r for r in table if r['valid_heading']]),('J18',[r for r in dev if r['method']=='J']),('D14',[r for r in dev if r['method']=='D'])]:
        for mode in modes:
            stats.append(dict(scope=name,mode=mode,n=len(sub),reverse=sum(r[mode+'_reverse'] for r in sub),
                 switches=sum(r[mode]!=r['actual'] for r in sub),vs_J=sum(r[mode]!=r['J'] for r in sub),
                 changed_on_observed_turn=(sum(r[mode]!=r['actual'] and r['actual_reverse'] for r in sub) if name in ('J18','D14') else None),
                 mean_extra=st.mean(r[mode+'_excess_pct'] for r in sub),mean_leg=st.mean(r[mode+'_leg'] for r in sub)))
    write('variants',stats)
    return data

def remember(mem,t,center,rad,ttl):
    live=[(v,p) for v,p in mem if 0<=t-v<ttl and math.dist(center,p)>rad]
    return (live+[(t,center)])[-4:]
def replay(data):
    out=[];cases=[]
    dispatch=defaultdict(list)
    for x in read('v637','dispatch'):dispatch[x['id']].append(x)
    for ttl,rad in [(30,.01),(30,.05),(30,.1),(30,.2),(30,.4),(5,.1),(15,.1),(15,.05),(60,.1)]:
        for r in read('v637','episodes'):
            if r['status']=='HOLD':continue
            mem=[];stats=Counter()
            for x in dispatch[r['id']]:
                t=float(x['start'])
                mem=[(v,p) for v,p in mem if 0<=t-v<ttl]
                stats['goals']+=1
                if mem:
                    d,E,L,p=data[x['id'],x['decision']]
                    keep=[i for i in p if all(math.dist(p[i],pt)>rad for v,pt in mem)]
                    k,C,c,a=scores(d,E,L,p,keep)
                    alt=choose(C,c,a,L,x['method'])
                    selected=d['core_selected_first']
                    hit=selected not in keep
                    stats['active']+=1
                    stats['filtered']+=len(p)-len(keep)
                    stats['hit']+=hit
                    stats['empty']+=not C
                    stats['switch']+=alt!=selected
                    if hit and C:stats['replace']+=1
                    if (ttl,rad) in [(30,.1),(15,.05)]:
                        cases.append(dict(radius=rad,ttl=ttl,id=r['id'],decision=x['decision'],status=r['status'],age=t-mem[-1][0],original=selected,prior_memory=len(mem),
                            removed=len(p)-len(keep),hit=int(hit),direct=sum(math.isfinite(E[0,i]) for i in keep),k=k,
                            feasible=len(C),alternative=alt,other_dist=math.dist(p[alt],p[selected]) if alt else None,
                            original_k=d['solved_horizon'],outside_pool=d['candidate_pool_pre_truncation']['truncated_count']))
                if x['no_progress']=='1' and x['terminal']=='5':
                    mem=remember(mem,float(x['end']),xy(x),rad,ttl)
                    stats['trigger']+=1
            out.append(dict(id=r['id'],status=r['status'],radius=rad,ttl=ttl,**{k:stats[k] for k in 'goals trigger active filtered hit empty switch replace'.split()}))
    agg=[]
    for radius,ttl in dict.fromkeys((z['radius'],z['ttl']) for z in out):
        for ok in [False,True]:
            sub=[z for z in out if z['radius']==radius and z['ttl']==ttl and (z['status']=='SUCCESS')==ok]
            agg.append(dict(radius=radius,ttl=ttl,cohort='success' if ok else 'failure',episodes=len(sub),
                exposed=sum(z['active']>0 for z in sub),**{k:sum(z[k] for z in sub) for k in 'goals trigger active filtered hit empty switch replace'.split()}))
    write('sensitivity',agg)
    write('memory',out);write('alternatives',cases)
if __name__=='__main__':replay(rescore())
