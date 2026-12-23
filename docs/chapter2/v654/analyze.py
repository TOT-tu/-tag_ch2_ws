import csv, json, re, sys
from pathlib import Path
import numpy as np
from scipy import stats

D = Path(__file__).resolve().parent

def save(name,rows):
    with (D/(name+'.csv')).open('w') as f:
        w=csv.DictWriter(f,fieldnames=list(dict.fromkeys(k for r in rows for k in r)),lineterminator='\n')
        w.writeheader()
        for r in rows:
            w.writerow({k:json.dumps(v,ensure_ascii=False) if isinstance(v,(dict,list)) else v for k,v in r.items()})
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

root=Path(sys.argv[1])
rows=[];cold=[];events=[]
methods=['O12','P_DP','J_NODA','JDA','ME','WFD']
for version in (650,653):
    runs=root/f'TAG_CH2_V{version}/runs'
    for path in sorted(runs.glob('*/receipt.json')):
        r=json.loads(path.read_text())
        q=r['request']
        assert q['run_id']==int(path.parent.name)
        if r['state']=='COLD':
            assert r['starts']==0
            cold.append(dict(**q,recovery=q['run_id']+100))
            continue
        assert r['state']=='RECORDED' and r['starts']==1
        z=dict(**q,batch=version,reg20=r['registration']['status'],reg15=r['sensitivity'])
        for k in fields+['reason','endpoint','first_return','return_attempts','roi','sha256']:
            z[k]=r.get(k)
        if q['method'] in methods[:4]:
            assert z['endpoint']=='PASS'
            log=(path.parent/'episode/explorer.log').read_text()
            stalls=re.findall(r'NO_PROGRESS_MEMORY dispatch_id=(\d+) x=(\S+) y=(\S+)',log)
            z['no_progress']=len(stalls)
            for k,x,y in stalls:
                assert re.search(fr'dispatch_id={k} NavigateToPose terminal_status=5\b',log)
                events.append(dict(**q,dispatch=k,x=x,y=y))
        rows.append(z)
assert len(rows)==144 and len(cold)==4 and len({r['slot'] for r in rows})==144
for c in cold:
    t,=[x for x in rows if x['run_id']==c['recovery']]
    assert all(t[k]==c[k] for k in ('block','seed','method','slot','order','start'))
save('runs',rows);save('cold',cold);save('stalls',events)
desc=[];rates=[];pairs=[];tests=[];starts=[]
for scene in ('bookstore','corridor','all'):
    g=[x for x in rows if scene in ('all',x['scene'])]
    for m in methods:
        h=[x for x in g if x['method']==m]
        assert len(h)==(24 if scene=='all' else 12)
        ok=[x for x in h if x['endpoint']=='PASS']
        a=dict(scene=scene,method=m)
        counts=dict(success=len(ok),first=sum(x['first_return'] for x in h),
                    **{k:sum(x[k]=='PASS' for x in h) for k in ['reg20','reg15']})
        rates.append(dict(**a,n=len(h),**counts,**{k+'_rate':v/len(h) for k,v in counts.items()}))
        for k in fields:
            desc.append(dict(**a,metric=k,**summary([x[k] for x in ok])))
        if scene!='all' and m in methods[:4]:
            for start in sorted({x['start'] for x in h}):
                u=[x for x in h if x['start']==start]
                assert len(u)==4
                starts.append(dict(**a,start=start,stall_total=sum(x['no_progress'] for x in u),
                    **{k+'_'+fn.__name__:fn([x[k] for x in u]) for k in
                    ['explore_distance_m','total_time_s','reverse120','no_progress'] for fn in [np.mean,np.median]}))
    if scene=='all':continue
    for left,right in [('J_NODA','P_DP'),('JDA','J_NODA'),('JDA','P_DP'),('J_NODA','O12')]:
        a=dict(scene=scene,contrast=left+'-'+right)
        diff=[]
        for b in sorted({x['block'] for x in g}):
            u={x['method']:x for x in g if x['block']==b}
            assert set(u)==set(methods) and len({(x['seed'],x['start']) for x in u.values()})==1
            l,r=u[left],u[right]
            diff.append(dict(**a,block=b,seed=l['seed'],left=l['run_id'],right=r['run_id'],
                             **{k:l[k]-r[k] for k in fields}))
        pairs.extend(diff)
        for k in fields:
            x=[z[k] for z in diff]
            t=test(x)
            y=np.round(x,9);y=y[y!=0]
            ranks=stats.rankdata(abs(y))
            sums=np.array([0.])
            for v in ranks:sums=np.r_[sums+v,sums-v]
            assert np.mean(abs(sums)>=abs(np.sign(y)@ranks))==t['p']
            tests.append(dict(**a,metric=k,**t))

def holm(group,name):
    p=0
    for i,t in enumerate(sorted(group,key=lambda t:t['p'])):
        p=max(p,min(1,(len(group)-i)*t['p']))
        t[name]=p
for scene in ('bookstore','corridor'):
    group=[r for r in tests if r['scene']==scene]
    holm(group,'holm_scene24')
    for k in fields:holm([r for r in group if r['metric']==k],'holm_metric4')
holm(tests,'holm_all48')
for name,data in [('rates',rates),('descriptive',desc),('pairs',pairs),('tests',tests),('starts',starts)]:
    save(name,data)
print(len(rows),len(pairs),len(tests),len(events))

for r in rows:
    if r['batch']!=653:continue
    e=root/'TAG_CH2_V653/runs'/str(r['run_id'])/'episode'
    data=json.loads((e/'prestart_parameter_readback.json').read_text())['parameter_results']
    direction=r['method']=='J_NODA'
    for params in data.values():
        assert all(t['status']=='PASS' and t['actual_value']==t['expected_value'] for t in params)
        p={t['name']:t['actual_value'] for t in params}
        assert p['tag_ch2_selection_strategy']==('FULL_PLANCOST_DIRECTION_V1' if direction else 'FULL_PLANCOST_DP_V1')
    p={t['name']:t['actual_value'] for t in data['/tag_ch2_online_decision_node']}
    assert p['path_tangent']==p['reverse_guard']==direction and not p['da_direction_gate']
    assert p['planning_horizon']==p['max_candidates']==4 and p['full_plancost_episode_query_budget']==450
    assert not p['reserve_largest_frontier'] and p['candidate_gain_exponent']==0
    log=(e/'explorer.log').read_text()
    if not r['first_return']:
        assert r['run_id']==653026 and r['return_attempts']==3
        assert re.findall('terminal_status=(\\d+)',log)[-3:]==['6','6','4']

with (D/'statistics.md').open('w') as f:
    def table(title,cols,records):
        print('##',title,file=f)
        print('\n| '+' | '.join(cols.split())+' |',file=f)
        print('|'+'---|'*len(cols.split()),file=f)
        for record in records:print('| '+' | '.join(map(str,record))+' |',file=f)
        print(file=f)
    print('# V6.54 统计附表\n\nJDA 表示 J-DA。耗时为仿真秒，里程为米。连续指标限成功局，单元格为均值 ± 样本标准差 / 中位数 [IQR 宽度]。\n',file=f)
    table('全样本资格与成功率','场景 方法 总数 达标 首返 配准0.20 配准0.15',
          [[v['scene'],v['method'],v['n']]+[f"{v[k]} ({100*v[k+'_rate']:.1f}%)" for k in ('success','first','reg20','reg15')] for v in rates])
    def cell(v):
        if not v['n']:return '—'
        return f"{v['mean']:.2f} ± {v['sd']:.2f} / {v['median']:.2f} [{v['iqr']:.2f}]"
    table('成功局表现','场景 方法 n 里程 探索 返航 全程 >90° >120°',
          [[v['scene'],v['method'],v['n']]+[cell(a) for a in desc[i:i+6]] for i,v in enumerate(desc) if not i%6])
    table('逐起点均值与无进展总数','起点 方法 里程 全程 急折返 无进展合计',
          [[v['start'],v['method']]+[f"{v[k+'_mean']:.2f}" for k in ('explore_distance_m','total_time_s','reverse120')]+[v['stall_total']] for v in starts])
    table('每项12对，按场景24项校正','场景 差值 指标 均差 95%CI p Holm 秩双列相关',
          [[t['scene'],t['contrast'],t['metric'],f"{t['mean']:.3f}",f"[{t['lo']:.3f}, {t['hi']:.3f}]",
            f"{t['p']:.6f}",f"{t['holm_scene24']:.6f}",f"{t['rb']:.3f}"] for t in tests])
p=D/'statistics.md'; p.write_text(p.read_text().rstrip()+'\n')
