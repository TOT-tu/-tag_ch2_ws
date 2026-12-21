import json,re,sys
from pathlib import Path
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
def read(p):return json.loads(p.read_bytes())
def lines(p):return [json.loads(s) for s in p.open()]
def analyze(n,ax,label,color):
 p=Path('runs')/str(n)
 e=p/'episode'
 r=read(e/'episode_request.json')
 seed=read(e/'gazebo_seed.json')
 assert seed['episode_id']==r['episode_id'] and '--seed 20264401' in seed['cmd'][1]
 assert r['scene_id']=='warehouse' and r['start_alias']=='W0' and r['formal_episode_admission']=='NOT_ADMITTED'
 log=(e/'frontier_explorer.log').read_text()
 goals=re.findall(r'dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=(\w+)',log)
 terms=re.findall(r'dispatch_id=(\d+) NavigateToPose terminal_status=(\d+) goal_uuid=(\w+)',log)
 assert goals and len(goals)==len(set(u for i,u in goals)) and sorted(goals)==sorted((i,u) for i,s,u in terms if s in '456')
 ev=lines(e/'metrics/episode_boundary_events.jsonl')
 od=[z for z in lines(e/'nav_diagnostic/odom_pose.jsonl') if z['record_validity']=='VALID']
 assert all(z['frame_id']=='odom' and z['episode_id']==r['episode_id'] for z in od)
 t,x,y=np.array([[z['header_stamp_ns'],z['payload']['position']['x'],z['payload']['position']['y']] for z in od]).T
 assert min(np.diff(t))>=0
 m=read(e/'metrics/episode_interval_metrics.json')
 assert m['episode_id']==r['episode_id']
 a=ev[0]['sim_time_ns']
 if len(ev)==1:
  stop=int(re.findall(r'EXPLORATION_SESSION_STOP_REQUESTED (?!.*reason_category=INITIALIZATION).*?monotonic_timestamp_ns=(\d+)',log)[0])
  anchors=[z for z in lines(e/'nav_diagnostic/observer_clock_anchors.jsonl') if z['record_validity']=='VALID']
  u=[z['receive_monotonic_ns'] for z in anchors]
  assert u[0]<stop<u[-1]
  i=np.searchsorted(u,stop)
  assert u[i]-u[i-1]<1e9
  b=np.interp(stop,u,[z['latest_clock_ns'] for z in anchors])
  dist=np.interp([a,b],t,np.r_[0,np.cumsum(np.hypot(np.diff(x),np.diff(y)))])
  print('partial to stop',n,(b-a)/1e9,dist[1]-dist[0],(u[i]-u[i-1])/1e9)
  label+=f'  |  stopped at {(b-a)/1e9:.1f} s'
  print('distance by 180 s',float(np.interp(a+180e9,t,np.r_[0,np.cumsum(np.hypot(np.diff(x),np.diff(y)))]))-dist[0])
  ax.scatter(np.interp(b,t,x),np.interp(b,t,y),marker='X',color='#b13f21',s=65,zorder=5,label='Stopped')
 else:b=ev[1]['sim_time_ns']
 assert t[0]<=a<b<=t[-1]
 for mask,c,l in [((t>=a)&(t<=b),color,'Exploration'),((t>b)&(len(ev)>1),'#bd521d','Return')]:
  if not mask.any():continue
  ax.plot(x[mask],y[mask],color=c,lw=1.6,label=l)
 ax.scatter([0],[0],marker='*',color='#171c27',s=90,zorder=5,label='Start')
 ax.set_title(label,fontsize=12);ax.set_aspect('equal',adjustable='box');ax.grid(alpha=.22);ax.set_xlabel('odom x (m)')
 assert len(ev)==1 and m['measurement_status']=='NOT_MEASURED'
 ds=[read(f) for f in e.glob('decision_*_traces.json')]
 assert bool(ds)==label.startswith('J')
 chosen=[d for d in ds if d['core_selected_first'] and not d['publish_stage_rejected']]
 assert all(not d['submission_uncertain_query_count'] for d in ds)
 if ds:
  assert len(ds)==40 and len(chosen)==30
  assert sum(q['submitted'] for d in ds for q in d['query_trace'])==sum(d['submitted_q'] for d in ds)==262
  assert sum(d['horizon_clamped_by_candidate_count'] for d in chosen)==18
  assert not any(d['horizon_shortened_by_infeasibility'] for d in ds)
  last=read(e/'decision_40_traces.json')['query_trace'][-1]
  assert (last['source'],last['target'],last['admission_kind'])==(4,2,'NO_RESULT')
  bench=(e/'benchmark.log').read_text()
  assert bench.index('worldToMap failed: mx,my: 6,610')<bench.index('planner_server-4]: process has died [pid 466, exit code -11')<bench.index('CRITICAL FAILURE: SERVER planner_server IS DOWN')
  assert 'oracle_reason=PRE_NOT_IDLE' in (e/'process_cleanup_summary.txt').read_text()
  assert read(e/'oracle_cleanup_status.json')['status']=='ORACLE_IDLE_CONFIRMED'
 print(n,label,len(goals),terms[-1],m['measurement_status'],{k:m.get(k) for k in ['explore_distance_m','explore_time_s','return_time_s','total_time_s']},'queries',sum(d['submitted_q'] for d in ds),'selected',len(chosen),'infeasible reductions',sum(d['horizon_shortened_by_infeasibility'] for d in chosen))
fig,axes=plt.subplots(1,2,sharex=True,sharey=True,figsize=(11,6),layout='constrained')
for ax,n,l,c in zip(axes,sys.argv[1:],['O (12/8)','J (4/4)'],['#216493','#007862']):analyze(n,ax,l,c)
axes[0].set_ylabel('odom y (m)');axes[1].legend(loc='best',fontsize=8)
fig.suptitle('Warehouse   /   W0   /   Seed 20264401   /   Both runs incomplete')
fig.savefig('warehouse.png',dpi=180)
