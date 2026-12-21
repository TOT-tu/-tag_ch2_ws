"""Common 1 m odometry definition for all exploration dispatches, and handoff wall clocks."""
import csv, json, math, re, statistics as st, sys
from bisect import bisect_left
from pathlib import Path
from scripts.e2.formal_slot import row_for
from scripts.e2.v641_pilot import REFERENCES

D=Path(__file__).resolve().parent
W=Path.home()/'TAG_CH2_V641'
sys.path.insert(0,str(D.parent/'v640'))
from analyze import chord
from replay import read

def save(name,data):
    if not data:return
    with (D/(name+'.csv')).open('w') as f:
        w=csv.DictWriter(f,fieldnames=list(dict.fromkeys(k for x in data for k in x)),lineterminator='\n')
        w.writeheader()
        for x in data:w.writerow({k:round(v,6) if isinstance(v,float) else v for k,v in x.items()})

def j(f):return json.loads(f.read_bytes())
def records(f):
    with f.open() as h:
        for s in h:yield json.loads(s)
def med(v):return st.median(v) if v else None

def analyze(n,method,block,e):
    log=(e/'frontier_explorer.log').read_text()
    status=j(e/'runtime_stop_trigger.json')['reason']
    marks=list(records(e/'metrics/episode_boundary_events.jsonl'))
    success=marks[-1]['event']=='RETURN_SUCCEEDED'
    nav=e/'nav_diagnostic'
    times={}
    for x in records(nav/'navigate_status.jsonl'):
        times.setdefault(x['goal_uuid'],{}).setdefault(x['event_type'],x['latest_clock_ns']/1e9)
    actions=re.findall(r'\[(\d+\.\d+)\] .*?dispatch_id=(\d+) NavigateToPose (goal accepted|terminal_status=[456]) goal_uuid=(\w+)',log)
    accepted=[(float(t),i,u) for t,i,a,u in actions if a=='goal accepted']
    ended={u:(float(t),a[-1]) for t,i,a,u in actions if a.startswith('terminal')}
    assert len(accepted)==len(ended)>0
    goals=accepted[:-1] if success else accepted
    od=[(x['header_stamp_ns']/1e9,x['payload']['position']) for x in records(nav/'odom_pose.jsonl') if x['record_validity']=='VALID' and x['frame_id']=='odom']
    t=[x for x,v in od];p=[(v['x'],v['y']) for x,v in od]
    def ix(u):
        k=bisect_left(t,u)
        i=min([max(0,k-1),min(k,len(t)-1)],key=lambda i:abs(t[i]-u))
        assert abs(t[i]-u)<.15
        return i
    grid=re.findall(r'phase=dispatch .*?decision=(\d+) .*? x=([-+\de.]+) y=([-+\de.]+)',log)
    assert len(grid)==len(goals),(n,len(grid),len(goals))
    reasons=dict(re.findall(r'PREEMPTION_EVALUATED dispatch_id=(\d+) .*?cancel_reason=(.*)',log))
    row=dict(id=n,block=block,method=method,status='SUCCESS' if success else status,goals=len(goals))
    if success:
        m=j(e/'metrics/episode_interval_metrics.json')
        assert m['measurement_status']=='PASS'
        for k in ['explore_distance_m','explore_time_s','return_time_s','total_time_s']:row[k]=m[k]
    ds=[]
    for k,(a,i,u) in enumerate(goals):
        l=ix(times[u]['EXECUTING']);h=ix(times[u][{'4':'SUCCEEDED','5':'CANCELED','6':'ABORTED'}[ended[u][1]]])
        x=chord(t,p,l,0,-1,1);y=chord(t,p,l,h,1,1)
        deg=None if None in (x,y) else math.degrees(math.acos(math.cos(x-y)))
        delta=math.dist(*[list(map(float,g[1:])) for g in grid[k:k+2]]) if k+1<len(goals) else None
        ds.append(dict(id=n,dispatch=i,decision=grid[k][0],angle=deg,next_delta=delta,
                  no_progress=int(reasons.get(i)=='FULL_NAVIGATION_NO_PROGRESS'),
                  gap_s=(a-ended[goals[k-1][2]][0]) if k else None))
    row.update(turns=sum((d['angle'] or 0)>120 for d in ds),valid=sum(d['angle']!=None for d in ds),
               no_progress=sum(d['no_progress'] for d in ds),repeats=sum(d['no_progress'] and d['next_delta']!=None and d['next_delta']<=.05 for d in ds),
               gap_median_s=med([d['gap_s'] for d in ds[1:]]),gap_sum_s=sum(d['gap_s'] for d in ds[1:]))
    seq=re.findall(r'\[(\d+\.\d+)\] .*?TAG_CH2 (decision requested;|decision cancelled: MAP_REBUILD_REQUIRED)',log)
    waits=[float(b)-float(a) for (a,A),(b,B) in zip(seq,seq[1:]) if A.startswith('decision cancelled') and B.startswith('decision requested')]
    if method!='O':
        row.update(rebuilds=sum('cancelled' in a for _,a in seq),wait_n=len(waits),wait_s=sum(waits),median_wait_s=med(waits))
        traces=[j(f) for f in e.glob('decision_*_traces.json')]
        row['queries']=sum(z['submitted_q'] for z in traces)
        row['discarded']=sum(z['discarded_query_count'] for z in traces)
    if method=='newJ':
        row.update(early=log.count('phase=geometry_wake '),timer=log.count('phase=recovery_timer '),memory=log.count('NO_PROGRESS_MEMORY '))
        phases={}
        for line in (log+'\n'+(e/'tag_ch2_online.log').read_text()).splitlines():
            if 'CH2_TIMING phase=' not in line:continue
            b=dict(re.findall(r'(\w+)=([^ ]+)',line.split('CH2_TIMING ')[1]))
            if 'decision' in b and b['decision']!='0':
                phases.setdefault((b['session'],int(b['decision'])),{})[b['phase']]=b
        for d in ds:
            k=int(d['decision']); z,=[r for r in traces if r['decision_id']==k]
            raw=j(e/f'decision_{k}.json')
            assert raw['decision_id']==k and raw['session_id']==z['candidate_pool_pre_truncation']['session_id']
            ph=phases[raw['session_id'],k]
            assert ph['goal_response']['dispatch']==d['dispatch'] and ph['goal_response']['accepted']=='1'
            def ns(key,f='ns'):return int(ph[key][f])
            spans=[ns('request'),ns('request_rx'),ns('inputs','aligned_ns'),ns('inputs'),ns('matrix'),ns('matrix','end_ns'),ns('result_tx'),ns('result_rx'),ns('goal_send'),ns('goal_response')]
            for key,a,b in zip('request sync preparation scheduling matrix publication result_delivery dispatch action'.split(),spans,spans[1:]):
                d[key+'_ms']=(b-a)/1e6
            d['total_ms']=(spans[-1]-spans[0])/1e6
            d['tangent']=int(any(s['tangent_used'] for s in z['first_goal_scores']))
            d['excluded']=sum(s['reverse_excluded'] for s in z['first_goal_scores'])
        row.update(tangent=sum(d['tangent'] for d in ds),guard_rounds=sum(d['excluded']>0 for d in ds),request_ms=med([d['total_ms'] for d in ds]))
    return row,ds

def main():
    rows=[];ds=[]
    for run,slot in REFERENCES.items():
        ref=row_for(slot)
        for r in read('v636','episodes'):
            if r['block']!=ref['block_id'] or r['method'] not in ('J','O'):continue
            assert int(r['seed'])==ref['seed']
            n=int(r['id'])
            row,g=analyze(n,r['method'],r['block'],Path(row_for(n-635000)['evidence_path'])/'episode')
            assert row['status']==r['status'] and row['no_progress']==int(r['no_progress'])
            rows.append(row);ds+=g
        e=W/'runs'/str(run)/'episode'
        if (e/'runtime_stop_trigger.json').exists() and (W/f'{run}.rc').exists():
            row,g=analyze(run,'newJ',ref['block_id'],e)
            rows.append(row);ds+=g
    save('pairs',rows);save('dispatch',ds)
    print(len(rows),'episodes',len(ds),'exploration dispatches')
if __name__=='__main__':main()
