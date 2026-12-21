from replay import *

def summarize():
    e=read('v637','episodes')
    by={(x['block'],x['method']):x for x in e}
    goals=defaultdict(list)
    for x in read('v637','dispatch'):goals[x['id']].append(x)
    assert len(by)==60
    pools=[];clock=[];pairs=[];scene=[]
    for x in e:
        m=x['method']
        if m not in 'POJ':continue
        rid=x['id'];g=goals[rid]
        log=(root(rid)/'frontier_explorer.log').read_text()
        if m=='O':assert "solver='dp', dp_candidate_limit=12, dp_planning_horizon=8" in log
        ns=[int(u)-int(v) for u,v in re.findall(r'(?:MRTSP|FULL)_ENDPOINTS .*?invalid=0 clusters=(\d+) excluded=(\d+)',log)]
        t=[float(z['end'])-float(z['start']) for z in g]
        gaps=[float(b['start'])-float(a['end']) for a,b in zip(g,g[1:])]
        r=dict(id=rid,method=m,block=x['block'],status=x['status'],goals=len(g),action_median=st.median(t),
            gap_median=st.median(gaps),gap_sum=sum(gaps),canceled=sum(z['terminal']=='5' for z in g),
            near=sum(z['reason'].startswith('active frontier considered complete') for z in g),
            blocked=sum('blocked' in z['reason'] for z in g),
            snapshots=len(ns),mean_pool_proxy=st.mean(ns),max_proxy=max(ns),over4=sum(n>4 for n in ns),
            over8=sum(n>8 for n in ns),over12=sum(n>12 for n in ns))
        if m!='O':
            for z in g:
                d,E,L,p=matrix(z)
                pool=d['candidate_pool_pre_truncation']
                h,C=path_costs(E,p)
                assert h==d['solved_horizon']
                record=dict(id=rid,block=x['block'],method=m,decision=z['decision'],m=len(p),
                    valid=pool['valid_count_before_truncation_n'],dropped=pool['truncated_count'],k=h)
                for depth in [1,2,4]:
                    k,alt=path_costs(E,p,depth)
                    record[f'h{depth}']=k
                    record[f'switch{depth}']=int(alt[d['core_selected_first']]>min(alt.values())+.0003) if d['core_selected_first'] in alt else 1
                if m=='P':
                    # Euclidean control only, not a reconstruction of native MRTSP.
                    coords={0:xy(d['robot_position']),**p}
                    eu={(i,j):math.dist(coords[i],coords[j]) for i,j in E}
                    _,ec=path_costs(eu,p)
                    chosen=d['core_selected_first']
                    record['euclidean_switch']=int(ec[chosen]>min(ec.values())+.0003)
                pools.append(record)
            if x['status']=='SUCCESS':
                requests=[];u=None
                for ts,ev in re.findall(r'\[(\d+\.\d+)\] .*?TAG_CH2 (decision requested;|DECISION_ACCEPTED|decision cancelled:)',log):
                    if ev=='decision requested;':
                        assert u is None
                        u=float(ts)
                    else:
                        assert u and float(ts)>=u
                        requests.append(float(ts)-u);u=None
                assert not u and len(requests)==sum(s['id']==rid for s in read('v636','decisions'))
                r.update(wall=sum(requests),retries=len(requests)-len(g))
        clock.append(r)
    idx={x['id']:x for x in clock}
    for m in 'JP':
        for b in sorted(set(x['block'] for x in e)):
            a,o=by[b,m],by[b,'O']
            assert o['status']=='SUCCESS'
            row=dict(pair=m+'-O',block=b,method_id=a['id'],O=o['id'],status=a['status'])
            if a['status']=='SUCCESS':
                u,v=idx[a['id']],idx[o['id']]
                row.update({k:float(a[k])-float(o[k]) for k in 'explore_m explore_s total move turn still_active still_gap unknown ret ret_m'.split()})
                row['still']=row['still_active']+row['still_gap']
                assert abs(sum(row[k] for k in 'move turn still unknown ret'.split())-row['total'])<1e-5
                for k in 'goals gap_median gap_sum near blocked canceled'.split():row[k]=u[k]-v[k]
                row['wall']=u['wall']
                row['first_goal_delta']=math.dist(xy(goals[a['id']][0]),xy(goals[o['id']][0]))
            pairs.append(row)
        for s in ['B','C','']:
            group=[x for x in pairs if x['pair']==m+'-O' and x['block'].startswith(s)]
            good=[x for x in group if x['status']=='SUCCESS']
            fl=Counter(x['status'] for x in group)
            r=dict(pair=m+'-O',scene=s or 'all',n=len(good),budget=fl['GLOBAL_BUDGET'],timeout=fl['TIME_LIMIT_REACHED'],O_fail=0)
            for k in 'explore_m total still explore_s move turn still_active still_gap ret ret_m gap_median gap_sum goals'.split():
                vals=[x[k] for x in good]
                r[k]=st.median(vals);r[k+'_mean']=st.mean(vals)
                r[k+'_larger']=sum(v>1e-6 for v in vals)
            scene.append(r)
    for name,data in [('pool',pools),('switching',clock),('pairs',pairs),('scene',scene)]:write(name,data)
if __name__=='__main__':summarize()
