"""Read-only analysis. Run from Algorithm root with PYTHONPATH=."""
import hashlib,sys,math,json,csv,statistics as st
from pathlib import Path
from collections import Counter,defaultdict
from bisect import bisect_left
D=Path(__file__).resolve().parent
sys.path.insert(0,str(D.parent/'v638'))
from replay import read,root,matrix,scores,choose,path_costs,xy

def save(name,rows):
    with (D/(name+'.csv')).open('w') as f:
        w=csv.DictWriter(f,fieldnames=list(dict.fromkeys(k for r in rows for k in r)),lineterminator='\n')
        w.writeheader()
        for r in rows:w.writerow({k:round(v,6) if type(v)==float else v for k,v in r.items()})

def chord(t,p,start,end,step,s):
    j=start;dist=0
    while j!=end and dist<s:
        if abs(t[j+step]-t[j])>=.25:return None
        dist+=math.dist(p[j],p[j+step]);j+=step
    v=[step*(x-y) for x,y in zip(p[j],p[start])]
    return math.atan2(v[1],v[0]) if math.hypot(*v)>=.3 else None

def proxy():
    rows=[]; od={}
    for r in read('v637','deviations'):
        if r['method']!='J' or r['above_min']!='1':continue
        n=r['id']
        if n not in od:
            a=[json.loads(l) for l in (root(n)/'nav_diagnostic/odom_pose.jsonl').open()]
            assert all(x['record_validity']=='VALID' and x['frame_id']=='odom' for x in a)
            od[n]=[x['header_stamp_ns']/1e9 for x in a],[xy(x['payload']['position']) for x in a]
        t,p=od[n]
        def ix(k):
            u=float(r[k]); j=bisect_left(t,u)
            i=min((max(0,j-1),min(j,len(t)-1)),key=lambda i:abs(t[i]-u))
            assert abs(t[i]-u)<.15
            return i
        i,j=ix('start'),ix('end')
        d,E,L,P=matrix(r); h,C,c,a=scores(d,E,L,P,P)
        z=d['core_selected_first']; assert z==choose(C,c,a,L,'J')
        band=[b for b in C if C[b]<=1.1*min(C.values())+1e-9]
        row=dict(id=n,block=r['block'],decision=r['decision'],chosen=z,others=len(band)-1,
                 straight_guard=choose(C,c,a,L,'guard'),straight_deg=math.degrees(math.acos(c[z])) if d['motion_heading_valid'] else None)
        u=chord(t,p,i,0,-1,1)
        for s in (.5,.75,1):
            v=chord(t,p,i,j,1,s)
            angle=math.degrees(math.acos(math.cos(v-u))) if None not in (u,v) else None
            row['turn_'+str(s)]=angle
            if s==1:assert abs((angle or 0)-float(r['local_angle_deg'] or 0))<.001
            if angle!=None and row['straight_deg']!=None:row['abs_gap_'+str(s)]=abs(angle-row['straight_deg'])
        rows.append(row)
    assert len(rows)==18 and sum((x['turn_1'] or 0)>120 for x in rows)==5
    for s in ('.5','.75','1'):
        k=s if s=='1' else '0'+s
        vals=[x['abs_gap_'+k] for x in rows if 'abs_gap_'+k in x]
        print(k,len(vals),st.median(vals),sorted(vals)[math.ceil(.9*len(vals))-1],sum((x['turn_'+k] or 0)>120 for x in rows))
    save('turns',rows)

def pools():
    ok={x['method_id'] for x in read('v638','pairs') if x['pair']=='P-O' and x['status']=='SUCCESS'}
    ep={x['id']:x for x in read('v637','episodes')}
    prev={}; rows=[];keys=Counter();q=0
    for r in read('v638','scores'):
        d,E,L,p=matrix(r); n=r['id']; pool=d['candidate_pool_pre_truncation']
        m=len(p); v=pool['valid_count_before_truncation_n']
        assert m==min(v,4)
        for b in d['query_trace']+d['query_diagnostics']:keys.update(b.keys())
        q+=m*m
        if r['dispatched']!='1':continue
        a=set(p.values()); shared=len(a&prev.get(n,set())); prev[n]=a
        h,C=path_costs(E,p,4); z=d['core_selected_first']
        rows.append(dict(id=n,decision=r['decision'],method=r['method'],paired=int(n in ok),valid=v,m=m,
                         k3=d['solved_horizon'],k4=h,switch4=int(z not in C or C[z]>min(C.values())+.0003),
                         repeat_edges=shared*(shared-1),extra5=min(v,5)**2-m*m,extra6=min(v,6)**2-m*m))
    print('queries',q,[k for k in keys if 'path' in k or 'pose' in k])
    assert not set(keys)&{'poses','path','points','polyline'}
    save('pool',rows)
    out=[]
    for scope,g in [('P9',[x for x in rows if x['paired']]),('all',rows)]:
        print(scope,len(g),Counter(x['valid'] for x in g),sum(x['repeat_edges'] for x in g))
        for cap in (4,5,6):
            print(cap,sum(x['valid']>cap for x in g),sum(min(cap,x['valid'])**2 for x in g))
        big=[x for x in g if x['m']==4]
        print('full/switch/down3/down4',len(big),sum(x['switch4'] for x in big),sum(x['k3']<min(x['m'],3) for x in g),sum(x['k4']<x['m'] for x in g))
    for n in sorted({x["id"] for x in rows}):
        g=[x for x in rows if x['id']==n]; r=ep[n]
        out.append(dict(id=n,block=r['block'],status=r['status'],method=r['method'],original=int(r['queries']),**{'model'+str(c):int(r['queries'])+sum(x['extra'+str(c)] for x in g) for c in (5,6)}))
    assert sum(x['paired'] for x in rows)==86
    save('budgets',out)
    good=[r for r in out if r['status']=='SUCCESS']
    print(len(out),len(good),[(k,max(x[k] for x in good),sum(x[k]>450 for x in good)) for k in ['model5','model6']])

def geometry():
    rows=[]
    for r in read('v639','requests'):
        if r['cause'].endswith('VETO'):continue
        d=json.load((root(r['id'])/f"decision_{r['decision']}_traces.json").open())
        b=next(x for x in d['currency_diagnostics'] if x['geometry_incompatible'])
        layer='occupancy' if r['occupancy'] else 'cost'
        a,c=[b[k+'_'+layer+'_geometry'] for k in ('frozen','current')]
        assert a['frame_id']==c['frame_id']=='map' and a['resolution']==c['resolution']==.05 and a['yaw']==c['yaw']==0
        dx,dy=[(c['origin_'+j]-a['origin_'+j])/.05 for j in 'xy']
        dw,dh=[c[j]-a[j] for j in ('width','height')]
        aligned=max(abs(v-round(v)) for v in (dx,dy))<=.001
        contains=max(dx,dy,-dx-dw,-dy-dh)<=.001
        expanded=aligned and contains and (dw>0 or dh>0)
        diff=None
        if expanded:
            folder=root(r['id'])/'raw_costmap_pairs'
            A,B=b['frozen_cost_geometry'],b['current_cost_geometry']
            matches={}
            for f in folder.glob(f"*_d{r['decision']}_b{b['batch_id']}_f{b['freeze_id']}_o*.json"):
                m=json.load(f.open())
                if not m['geometry_incompatible'] or m['session_id']!=b['session_id']:continue
                if (m['frozen_content_version'],m['current_content_version'])!=(d['candidate_pool_pre_truncation']['cost_content_version'],b['after_cost_content']):continue
                if all(all(m[k+'_geometry'][v]==g[v] for v in ('width','height','origin_x','origin_y','resolution','frame_id')) for k,g in [('frozen',A),('current',B)]):
                    matches[m['frozen_cost_sha256'],m['current_cost_sha256']]=m
            assert len(matches)==1,(r['id'],len(matches))
            meta=next(iter(matches.values()));buf=(folder/Path(meta['pair_evidence_path']).name).read_bytes()
            w,h=A['width'],A['height']; W=B['width']
            assert A['origin_x']==B['origin_x'] and A['origin_y']==B['origin_y']
            old,new=buf[:107+w*h],buf[107+w*h:]
            assert len(new)==107+W*B['height']
            for name,data in [('frozen',old),('current',new)]:
                assert data.startswith(b"TAG_CH2_RAW_COST_V1")
                assert hashlib.sha256(data).hexdigest()==meta[name+'_cost_sha256']
            old,new=old[107:],new[107:]
            diff=sum(old[y*w+x]!=new[y*W+x] for y in range(h) for x in range(w))
        rows.append(dict(**r,raw_overlap_changed=diff,layer=layer,dx=dx,dy=dy,dw=dw,dh=dh,aligned=int(aligned),contains=int(contains),expanded=int(aligned and contains and (dw>0 or dh>0))))
    assert len(rows)==30 and sum(int(x['discarded']) for x in rows)==88
    save('geometry',rows)
    for g in [rows,[r for r in rows if r['expanded']]]:
        print(len(g),Counter((x['aligned'],x['contains']) for x in g),[sum(float(x[k]) for x in g) for k in ('discarded','round_ms','next_ms')])
if __name__=='__main__':
    proxy();pools();geometry()
