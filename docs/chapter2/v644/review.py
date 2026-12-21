"""Offline only. python3 -B review.py. Requires archived V641/642 inputs in HOME."""
import csv, json, math, re, shutil, subprocess, sys, tempfile
from pathlib import Path
from itertools import permutations, groupby
from collections import Counter
import numpy as np
D=Path(__file__).resolve().parent
assertions=__debug__
if not assertions: raise ValueError('require assertions')
with tempfile.TemporaryDirectory() as tmp:
    work=Path(tmp)/'v643'
    work.mkdir()
    (work.parent/'v642').mkdir()
    for f in ['v643/analyze.py','v642/comparison.csv']:
        shutil.copy(D.parent/f,work.parent/f)
    subprocess.run([sys.executable,'-B',work/'analyze.py'],check=True)
    for f in work.glob('*.csv'):
        assert f.read_bytes()==(D.parent/'v643'/f.name).read_bytes()
steps=list(csv.DictReader((D.parent/'v643/steps.csv').open()))
def save(name,data):
    assert data
    with (D/(name+'.csv')).open('w') as h:
        w=csv.DictWriter(h,data[0].keys(),lineterminator='\n')
        w.writeheader()
        w.writerows(data)
def point(p):return p['x'],p['y']
def angle(p,r):return math.atan2(p[1]-r[1],p[0]-r[0])
def diff(a,b):return abs(math.remainder(a-b,2*math.pi))
def read(p):return json.loads(p.read_bytes())
def order(seq,key):return sorted(seq,key=lambda i:(key(i),i))
def txt(x):return ' '.join(map(str,x))
def stamp(line):return int(re.search(r'\[(\d+\.\d+)\]',line)[1].replace('.',''))
pools=[];scores=[];skips=[];edges=[];terms=[];data=[]
for r in steps:
    if r['method']!='J':continue
    block=r['block']; step=int(r['step']); did=int(r['decision'])
    key=dict(block=block,step=step,decision=did)
    e=Path.home()/'TAG_CH2_V641/runs'/r['run']/'episode'
    z=read(e/f'decision_{did}_traces.json')
    pool=z['candidate_pool_pre_truncation']
    pos=point(pool['robot_position'])
    F={f['prefilter_rank']:f for f in pool['valid_candidates']}
    s={i:f['frontier_size'] for i,f in F.items()}
    d={i:f['euclidean_distance_m'] for i,f in F.items()}
    a={i:angle(point(f['representative_position']),pos) for i,f in F.items()}
    assert all(s[i]>0 and abs(d[i]-math.dist(pos,point(F[i]['representative_position'])))<1e-7 for i in F)
    top=lambda k:order(F,lambda i:d[i]/s[i]**k)
    assert top(0)==list(range(1,len(F)+1))
    old=top(0)[:4]
    def branch(deg):
        out=[]
        for i in top(.5):
            if all(diff(a[i],a[j])>=math.radians(deg) for j in out):out.append(i)
        return out+[i for i in top(.5) if i not in out]
    def proxy(i,yaw,scale):
        c=point(F[i]['center_point']);g=point(F[i]['centroid'])
        x=scale*math.dist(c,pos)
        path=max(x+math.dist(c,g),math.dist(g,pos))-1.5
        return path/s[i]+(x/.5+diff(yaw,angle(c,pos)))/math.sqrt(s[i])
    yaw=z['motion_heading_rad'] if z['motion_heading_valid'] else 0
    big=order(F,lambda i:-s[i])[0]
    options={'reserve':list(dict.fromkeys([1,big]+top(0))),'pin05':[1]+[i for i in top(.5) if i!=1],'pinBranch':[1]+[i for i in branch(45) if i!=1],'distance':top(0),'gain05':top(.5),'gain10':top(1),'branch45':branch(45),'branch60':branch(60),'branch90':branch(90),
             'MRTSP_proxy':order(F,lambda i:proxy(i,yaw,1))}
    sensitivity=[order(F,lambda i:proxy(i,t,k))[:4] for t in np.arange(24)*math.pi/12 for k in [1,1.5]]
    large={i for i in F if s[i]>=100}
    for method,seq in options.items():
        chosen=seq[:4]
        assert len(set(chosen))==len(old)
        pools.append(dict(**key,method=method,valid=len(F),original_ranks=txt(chosen),gains=txt(s[i] for i in chosen),
          swap=len(set(old)-set(chosen)),lost_actual=int(int(r['selected_rank']) not in chosen),
          max_kept=int(max(s[i] for i in chosen)==max(s.values())),large=len(large),large_kept=len(large.intersection(chosen)),
          sectors=len({int((a[i]%(2*math.pi))/(math.pi/3)) for i in chosen}),
          size_sum=sum(s[i] for i in chosen),nearest=int(1 in chosen),
          proxy_max_hits=sum(max(s[i] for i in x)==max(s.values()) for x in sensitivity) if method=='MRTSP_proxy' else ''))
    C={f['candidate_id']:f['source_index'] for f in z['frozen_candidates']}
    rank={f['pooled_candidate_id']:i for i,f in F.items() if f['admitted_to_pool']}
    assert sorted(rank.values())==old and all(C[i]==F[rank[i]]['source_index'] for i in C)
    G={i:s[rank[i]] for i in C}
    Q=z['query_trace']
    L={(q['source'],q['target']):q['physical_path_length_m'] for q in Q}
    assert len(Q)==len(L)==len(C)**2 and all(q['submitted'] and q['admission_accepted'] and q['cost_after']==q['physical_path_length_m'] for q in Q)
    assert set(L)=={(i,j) for i in [0,*C] for j in C if i!=j}
    for (i,j),v in L.items():edges.append(dict(**key,source=i,target=j,length=v,gain=G[j]))
    def solve(beta):
        fixed={}
        for seq in permutations(C,z['solved_horizon']):
            pairs=list(zip((0,)+seq,seq))
            if any(L[p] is None for p in pairs):continue
            cost=sum(L[i,j]*(max(G.values())/G[j])**beta for i,j in pairs)
            fixed[seq[0]]=min(fixed.get(seq[0],math.inf),cost)
        return fixed
    cost=solve(0)
    B={f['first']:f for f in z['first_goal_scores'] if f['fixed_first_cost'] is not None}
    assert set(B)==set(cost) and all(abs(cost[i]-B[i]['fixed_first_cost'])<.0002 for i in B)
    best=min(cost,key=cost.get);actual=z['selected_sequence'][0]
    assert best==int(r['min_id'])
    band=[i for i in B if B[i]['in_cost_band']]
    cos={i:B[i]['direction_cos'] for i in band}
    def da(i):
        out=[L[i,j] for j in C if j!=i and L[i,j]!=None]
        return np.mean(out)-L[0,i] if out else 0.
    assert all(abs(da(i)-B[i]['distance_advantage_m'])<.0002 for i in band)
    norm=max([1]+[L[0,i] for i in band])
    assert sorted(band)==sorted(i for i in B if cost[i]<=1.1*cost[best]+1e-8)
    for i in band:
        if B[i]['tangent_used']:
            path=np.array(next(q['first_metre'] for q in Q if q['source']==0 and q['target']==i))
            length=np.r_[0,np.cumsum(np.linalg.norm(np.diff(path,axis=0),axis=1))]
            x,y=[np.interp(.75,length,u)-u[0] for u in path.T]
            assert math.hypot(x,y)>.299 and abs(math.cos(math.atan2(y,x)-yaw)-cos[i])<.001
        assert abs(da(i)/norm+.2*cos[i]-B[i]['combined_score'])<.0001
        terms.append(dict(**key,id=i,rank=rank[i],size=G[i],cost=cost[i],direct=L[0,i],DA=da(i),normalized=da(i)/norm,cos=cos[i],guard=B[i]['reverse_excluded'],selected=i==actual))
    def record(name,i):
        premium=100*(cost[i]/cost[best]-1)
        scores.append(dict(**key,method=name,id=i,rank=rank[i],dp=best,J=actual,change=int(i!=actual),extra=int(i!=best),
            premium_pct=round(premium,5),cost=cost[i],direct=L[0,i],size=G[i],cos=cos.get(i,''),
            worse_both=int(i in cos and premium>.001 and cos[i]<cos[best]-1e-5),outside=int(i not in band),
            reversal=int(i in cos and cos[i]<-.5),guarded=int(B[i]['reverse_excluded'])))
    record('DP',best)
    for beta in [.1,.25,.5]:
        weighted=solve(beta)
        record('gainDP'+str(beta),min(weighted,key=weighted.get))
    for name,b,w,u,guard,pareto in [
        ('J',10,1,.2,True,False),('DA',10,1,0,False,False),('tangent',10,0,1,True,False),
        ('w025',10,.25,.2,True,False),('w010',10,.1,.2,True,False),
        ('band5',5,1,.2,True,False),('band3',3,1,.2,True,False),
        ('dirPareto',10,0,1,True,True),('w025Pareto',10,.25,.2,True,True),('margin',10,.25,.2,True,True),('pareto',10,1,.2,True,True),('bounded',3,.1,.2,True,True),('dir3',3,0,1,True,False)]:
        ids=[i for i in band if cost[i]<=cost[best]*(1+b/100)+1e-8]
        den=max([1]+[L[0,i] for i in ids])
        safe=[i for i in ids if cos[i]>=-.5]
        if guard and safe:ids=safe
        if pareto:ids=[i for i in ids if i==best or cos[i]>cos[best]+(.05 if name=='margin' else 1e-5)]
        pick=min(ids,key=lambda i:(-w*da(i)/den-u*cos[i],cost[i],i))
        if name=='J':assert pick==actual,(key,pick,actual)
        record(name,pick)
    params=read(e/'prestart_parameter_readback.json')['parameter_results']['/frontier_explorer']
    actual_params={x['name']:x['actual_value'] for x in params}
    assert actual_params['goal_preemption_enabled'] and actual_params['frontier_visit_tolerance']==.4
    assert actual_params['goal_preemption_lidar_min_reveal_length_m']==.5
    log=(e/'frontier_explorer.log').read_text().splitlines()
    assert not any('Skipping visible reveal gain gate' in l for l in log)
    hit=[(k,l) for k,l in enumerate(log) if f'NO_STABLE_REPLACEMENT dispatch_id={step} ' in l]
    assert len(hit)==int(r['skips'])
    if not hit:continue
    term,=[l for l in log if f'phase=terminal dispatch={step} ' in l]
    end=int(re.search(r' ns=(\d+)',term)[1])
    od=[json.loads(l) for l in (e/'nav_diagnostic/odom_pose.jsonl').read_text().splitlines()]
    t,x,y=np.array([[o['receive_monotonic_ns'],*point(o['payload']['position'])] for o in od if o['record_validity']=='VALID']).T
    path=np.r_[0,np.cumsum(np.hypot(np.diff(x),np.diff(y)))]
    prior=[]
    for num,(k,line) in enumerate(hit,1):
        dt=stamp(term)-stamp(line)
        remaining=np.interp(end,t,path)-np.interp(end-dt,t,path)
        assert dt>=0 and 0<=remaining<=float(r['active_m'])+.001
        if num==1:assert abs(remaining-float(r['first_skip_to_term_m']))<.00001
        gen=int(re.search('map_generation=(\\d+)',line)[1])
        prev=log[k-1]
        pts=re.findall(r'new_xy=([-+\de.]+),([-+\de.]+)',prev)
        good=f'FULL_ENDPOINTS map={gen} ' in prev and stamp(line)-stamp(prev)<50000000
        assert good
        current=[tuple(map(float,pt)) for pt in pts]
        near_pairs=[(i+1,j+1) for i,v in enumerate(prior) for j,u in enumerate(current) if math.dist(v,u)<.4]
        cancel_delta=next(stamp(l)-stamp(line) for l in log[k+1:] if f'PREEMPTION_EVALUATED dispatch_id={step} ' in l)
        assert 0<=cancel_delta<=dt
        prior=current
        skips.append(dict(**key,hit=num,overlapping_xy_pairs=len(near_pairs),to_cancel_s=cancel_delta/1e9,line=k+1,map=gen,remain_s=dt/1e9,remain_m=remaining,terminal=r['trigger'],
          preceding_same_map=good,logged_xy=txt(','.join(p) for p in pts) if good else ''))
assert len(skips)==43 and sum(x['hit']==1 for x in skips)==32 and len(edges)==600
for name,data in [('pools',pools),('choices',scores),('terms',terms),('edges',edges),('preempt',skips)]:save(name,data)
focus=['B0-R2','C1-R2']
def groups(rows,k):
    for x in dict.fromkeys(r[k] for r in rows):
        yield x,[r for r in rows if r[k]==x]
for file,rows,fields in [('filter',pools,'swap lost_actual max_kept large large_kept sectors size_sum nearest'),('ablation',scores,'change extra premium_pct direct size worse_both outside reversal guarded')]:
    summary=[]
    for name,rr in groups(rows,'method'):
        assert len(rr)==45
        row=dict(method=name)
        for f in fields.split():row[f]=round(sum(r[f] for r in rr),4)
        if file=='filter':row['changed_steps']=sum(r['swap']>0 for r in rr)
        if file=='ablation':row['mean_premium_pct']=round(row['premium_pct']/45,4)
        for b,i in [('B0-R2',2),('C1-R2',2),('C1-R2',3),('B0-R2',7)]:
            q,=[r for r in rr if r['block']==b and r['step']==i]
            row[b+'_step'+str(i)]=q.get('original_ranks',q.get('rank'))
        summary.append(row)
    save(file,summary)
for b,rr in groups(skips,'block'):
    first=[x for x in rr if x['hit']==1]
    print(b,len(rr),len(first),Counter(x['terminal'] for x in first),round(sum(x['remain_m'] for x in first),3),sum(x['preceding_same_map'] for x in rr))

assert sum(len(x['original_ranks'].split()) for x in pools if x['method']=='distance')==158
assert sum(x['valid'] for x in pools if x['method']=='distance')==357
assert sum(x['block'] in focus for x in skips)==13
assert all(x['preceding_same_map'] for x in skips)
assert all(x['overlapping_xy_pairs'] for x in skips if x['hit']>1)
assert sum(x['worse_both'] for x in scores if x['method']=='J')==6
assert not any(x['worse_both'] for x in scores if x['method']=='pareto')
for x in pools:
    if x['block']=='C1-R2' and x['step']==2:
        assert ('414' in x['gains'].split())==(x['method']!='distance')
# No extrapolation to edges absent from the production query logs.
joint=[]
for m,rr in groups(pools,'method'):
    available={(r['block'],r['step']) for r in rr if not r['swap']}
    def tally(mode,k):
        return sum(r[k] for r in scores if r['method']==mode and (r['block'],r['step']) in available)
    joint.append(dict(method=m,same_pool=len(available),unmeasured=45-len(available),
        J_worse=tally('J','worse_both'),gate_worse=tally('pareto','worse_both'),changed=tally('pareto','change')))
save('joint',joint)
assert len([r for r in pools if r['method']=='reserve' and r['lost_actual']])==1
for b in focus:
    target=[r for r in scores if r['block']==b and r['step']==2]
    assert {r['method']:r['rank'] for r in target if r['method'] in ('J','pareto','DP')}=={'J':4,'pareto':1,'DP':1}
    assert all(r['rank']==1 for r in scores if r['block']=='B0-R2' and r['step']==7)
for n in (642001,642002,642003,642004,642005):
    f=Path.home()/f'TAG_CH2_V642/runs/{n}/episode/frontier_explorer.log'
    assert 'sensor_effective_range_m=1.50, weight_distance_wd=1.00, weight_gain_ws=1.00, max_linear_speed_vmax=0.50, max_angular_speed_wmax=1.00' in f.read_text()
print('PASS 45 dispatches, 357 candidates, 600 directed relations, 43 skips')
