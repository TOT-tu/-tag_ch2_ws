"""Run offline from TAG_CH2_V642 with raw V635, V641 and V642 archives alongside."""
import json,csv,statistics as st
from pathlib import Path
def read(p):return json.loads(p.read_bytes())
def points(e):
    rows=[json.loads(x) for x in (e/'nav_diagnostic/observer_clock_anchors.jsonl').read_text().splitlines()]
    return [(r['receive_monotonic_ns'],r['latest_clock_ns']) for r in rows if r['record_validity']=='VALID']
def rtf(a):
    assert len(a)>1 and a[-1][0]>a[0][0] and a[-1][1]>a[0][1]
    return (a[-1][1]-a[0][1])/(a[-1][0]-a[0][0])
def result(n):
    if n<640000:p,=[d for d in Path('../TAG_CH2_V635/runs').glob('*_'+str(n)) if d.is_dir()]
    elif n<642000:p=Path('../TAG_CH2_V641/runs')/str(n)
    else:p=Path('runs')/str(n)
    e=p/'episode'
    a=points(e)
    wall=read(p.with_suffix('.attach.json'))['elapsed_s']
    m=read(e/'metrics/episode_interval_metrics.json')
    assert m['measurement_status']=='PASS' and 'RETURN_SUCCEEDED' in (e/'metrics/episode_boundary_events.jsonl').read_text()
    return [n,*[round(m[k],3) for k in ['explore_distance_m','explore_time_s','total_time_s']],round(wall,3),round(rtf(a),4)]
if __name__=='__main__':
    rows=[]
    for i,(b,o,j) in enumerate(zip(['B1-R1','C2-R1','B0-R2','C1-R2','B2-R1'],[13,28,31,49,21],[1,6,3,4,5]),1):
        for method,n in [('O12',635000+o),('J4',641000+j),('O4',642000+i)]:
            if method=='O4':
                if Path(f'{n+10}.audit').exists():n+=10
                if not Path(f'runs/{n}.attach.json').exists():continue
            rows.append([b,method,*result(n)])
    with open('comparison.csv','w') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow(['block','method','id','explore_m','explore_s','total_s','attach_wall_s','observer_rtf'])
        w.writerows(rows)
    for k in ['O12','O4','J4']:
        cols=zip(*(r[3:] for r in rows if r[1]==k))
        print(k,[round(st.mean(x),3) for x in cols])
