"""Descriptive paired comparisons. Never impute efficiency for non-success."""
import csv,statistics as st
from pathlib import Path
from collections import Counter
from analyze import write,OUT
methods='OPADJ'
runs=list(csv.DictReader((OUT/'episodes.csv').open()))
ds=list(csv.DictReader((OUT/'decisions.csv').open()))
blocks=sorted(set(r['block'] for r in runs))
idx={(r['block'],r['method']):r for r in runs}
assert len(idx)==len(runs)==60 and len(blocks)==12
metrics='explore_distance_m explore_time_s return_distance_m return_time_s total_distance_m total_time_s coverage first80_s approx80_m queries dp_ms'.split()
def median(v):
    return st.median(v) if v else None
def diff(a,b,k):
    if a[k] and b[k]:
        return float(a[k])-float(b[k])
pairs=[]; summary=[]; groups=[]; starts=[]; mechanism=[]
for scene in ['all','B','C']:
    for m in methods:
        rows=[r for r in runs if r['method']==m and scene in ('all',r['scene'])]
        good=[r for r in rows if r['status']=='SUCCESS']
        g=dict(scene=scene,method=m,n=len(rows),success=len(good),qualified=sum(r['qualified']=='1' for r in good))
        for k in metrics:
            g[k]=median([float(r[k]) for r in good if r[k]])
        groups.append(g)
    for a,b in ['JP','JA','JD','JO','AP','DP']:
        rows=[]
        for block in blocks:
            if scene!='all' and block[0]!=scene: continue
            x,y=idx[block,a],idx[block,b]
            assert x['seed']==y['seed']
            both=x['status']==y['status']=='SUCCESS'
            p=dict(pair=a+'-'+b,block=block,left=x['id'],right=y['id'],status_left=x['status'],status_right=y['status'],
                   both_qualified=int(x['qualified']==y['qualified']=='1'))
            for k in metrics:
                p[k]=diff(x,y,k) if both else None
            rows.append(p)
            if scene=='all':pairs.append(p)
        for scope in ['success','qualified']:
            for k in metrics:
                vals={r['block']:r[k] for r in rows if r[k]!=None and (scope=='success' or r['both_qualified'])}
                if not vals: continue
                points=[]
                for loc in sorted(set(s[:2] for s in vals)):
                    v=[t for s,t in vals.items() if s[:2]==loc]
                    points.append(st.mean(v))
                    if scene=='all':
                        starts.append(dict(pair=a+'-'+b,scope=scope,metric=k,start=loc,n=len(v),mean=st.mean(v)))
                v=list(vals.values())
                summary.append(dict(pair=a+'-'+b,scene=scene,scope=scope,metric=k,n=len(v),median=median(v),
                   minimum=min(v),maximum=max(v),negative=sum(z< -1e-6 for z in v),tie=sum(abs(z)<=1e-6 for z in v),
                   positive=sum(z>1e-6 for z in v),starts=len(points),
                   equal_start_mean=st.mean(points) if len(points)==(6 if scene=='all' else 3) else None))
for m in 'PADJ':
    t=[d for d in ds if d['method']==m]
    solved=[d for d in t if d['changed']!='']
    mechanism.append(dict(method=m,rounds=len(t),completed=sum(bool(d['enum_k']) for d in t),scored=len(solved),
        multi=sum(int(d['band'])>1 for d in solved) if m!='P' else None,
        higher_than_min=sum(int(d['changed']) for d in solved),direction_flip=sum(int(d['direction_flip']) for d in solved) if m=='J' else None,
        dp_median_ms=median([float(d['dp_ms']) for d in solved]),queries=sum(int(d['queries']) for d in t),
        dispatched=sum(int(d['dispatched']) for d in solved),currency_truncated=sum(int(d['truncated']) for d in t)))
for key,data in [('pairs',pairs),('summary',summary),('groups',groups),('starts',starts),('mechanism',mechanism)]:
    write(key,data)
