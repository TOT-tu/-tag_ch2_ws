from pathlib import Path as P
import json,re,csv,math,datetime as dt,statistics as st
H=P.home();root=H/'TAG_CH2_V619'; e=root/'runs/B0J_87007/episode';nav=e/'nav_diagnostic'
def load(f):return json.loads(f.read_bytes())
def dump(f,rows):
 with open(f+'.csv','w',newline='') as o:
  w=csv.writer(o,lineterminator='\n');w.writerows(rows)
def epoch(x):return dt.datetime.fromisoformat(x[:26]+'+00:00').timestamp()
rows=[['run','prev','finish_to_start_s','cleanup_mtime_to_create_s','slam_activate','stable','rviz_signal_line','rviz_minus11_line']]
for base in ['V610B_CHECK','V612_PILOT','V617','V619']:
 prev=None
 for path in sorted((H/('TAG_CH2_'+base)/'runs').glob('*.container_state.json'),key=lambda p:load(p)[0]['Created']):
  p=P(str(path).split('.container_state')[0]); b=p/'episode/benchmark.log'
  if not b.exists():continue
  d=load(path)[0];l=b.read_text(errors='replace').splitlines()
  def find(s):return next((i for i,x in enumerate(l,1) if re.search(s,x)),0)
  rows.append([p.name,prev[0] if prev else '',round(epoch(d['State']['StartedAt'])-prev[1],3) if prev else '',round(epoch(d['Created'])-prev[2],3) if prev and prev[2] else '',find(r'slam_toolbox.*Activating'),(b.parent/'environment_readiness_stable.json').exists(),find(r'rviz2.*signal_handler'),find(r'rviz2.*exit code -11')])
  f=p.with_suffix('.cleanup.txt');prev=(p.name,epoch(d['State']['FinishedAt']),f.stat().st_mtime if f.exists() else None)
dump('starts',rows)
assert all(0<x[-2]<x[-1] for x in rows[-3:])
log=(e/'frontier_explorer.log').read_text()
goals=re.findall(r'\[([\d.]+)\] .*dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=(\w+)',log)
end={u:(float(t),s) for t,s,u in re.findall(r'\[([\d.]+)\] .*NavigateToPose terminal_status=(\d+) goal_uuid=(\w+)',log)}
assert len(goals)==len(end)==10
def read(name):
 for l in (nav/(name+'.jsonl')).read_text().splitlines():
  v=json.loads(l)
  if v['record_validity']=='VALID':yield v['latest_clock_ns']/1e9,v['payload'],v.get('goal_uuid')
fb=list(read('navigate_feedback'));odom=list(read('odom_pose'))
flows=[list(read('velocity_'+k)) for k in ('upstream','collision_input','collision_output')]
bench=(e/'benchmark.log').read_text()
fails=[float(x) for x in re.findall(r'\[([\d.]+)\] .*Failed to make progress',bench)]
assert 'nav2_mppi_controller::MPPIController' in bench
assert next(x for x in load(e/'prestart_parameter_readback.json')['parameter_results']['/frontier_explorer'] if x['name']=='frontier_suppression_enabled')['actual_value'] is False
def extent(o):return max(math.dist(p,o[0]) for p in o)
def pts(a,b):return [(x['position']['x'],x['position']['y']) for t,x,_ in odom if a<=t<b]
def peak(z):return [max((abs(v[k]) for v in z),default=None) for k in ('linear_x','angular_z')]
def window(a,b):
 o=pts(a,b);z=[[v for t,v,_ in f if a<=t<b] for f in flows]
 return [len(o),extent(o),len(z[0]),*peak(z[0]),len(z[1]),*peak(z[1]),len(z[2]),*peak(z[2])]
head=['odom_n','extent_m','up_n','vx','wz','smooth_n','sx','sw','out_n','ox','ow']
summary=[['dispatch','uuid','first_feedback','last_feedback','duration','recovery_max','failed_progress','terminal','first_20s_static_window_end']]
windows=[['dispatch','from','to']+head]
for wall,i,u in goals:
 q=[(t,v) for t,v,g in fb if g==u];first=None; finish,s=end[u]
 if not q:print('no feedback',i);continue
 a=q[0][0];b=q[-1][0]
 for t in range(math.ceil(a),math.floor(b)-19):
  o=pts(t,t+20)
  if len(o)>=140 and extent(o)<.05:
   if first is None:first=t+20
   windows.append([i,t,t+20]+window(t,t+20))
 summary.append([i,u,a,b,round(b-a,3),max(x['number_of_recoveries'] for _,x in q),sum(float(wall)<=t<=finish for t in fails),s,first])
dump('goals',summary);dump('static20',windows)
dump('windows',[['from','to']+head]+[[a,b]+window(a,b) for a,b in [(56,66),(76,136),(146,156),(176,196),(276,296)]])
print('static20 count',len(windows)-1,'dispatches',sorted(set(x[0] for x in windows[1:])))
print('progress failures',len(fails),'snapshots',[(r['latest_clock_ns']/1e9,r['frame_id']) for r in map(json.loads,(nav/'costmap_snapshots/snapshot.jsonl').read_text().splitlines()) if r['goal_uuid']==goals[3][2]])
print('max odom gap',max(b[0]-a[0] for a,b in zip(odom,odom[1:]) if 76<=a[0]<136))
assert window(76,136)[:3]==[500,0,625] and window(76,136)[5:9]==[753,0,0,0]
sens=[['dispatch','epsilon','timeout','first_alert','odom_extent','max_feedback_gap']]
for _,i,u in goals:
 q=[(t,v['distance_remaining']) for t,v,g in fb if g==u]
 if not q:continue
 for ep in (.1,.25,.5):
  for wait in (10,20,30,45):
   last=q[0][0];ref=best=q[0][1];alarm=ext=None
   for t,d in q:
    if d<0 or not math.isfinite(d):continue
    best=min(best,d)
    if ref-best>=ep:last=t;ref=best
    if t-last>=wait:
     alarm=t;ext=extent(pts(t-wait,t));break
   sens.append([i,ep,wait,alarm,ext,round(max(y[0]-x[0] for x,y in zip(q,q[1:])),3)])
dump('shadow',sens)
print('alerts',sorted(set(x[0] for x in sens[1:] if x[3])),len(sens)-1)
print('matched', [x for x in sens if x[1:3]==[.25,20] and x[3]])
cmp=[['dispatch','first_distance','first_positive','raw20','positive20','joint20','joint_max_motion_m','positive_max_motion_m']]
for _,i,u in goals:
 q=[(t,v['distance_remaining']) for t,v,g in fb if g==u];z=next(j for j,x in enumerate(q) if x[1]>0)
 def replay(seq,joint=False):
  last=seq[0][0];ref=best=seq[0][1]
  for t,d in seq:
   best=min(best,d)
   if ref-best>=.25:last=t;ref=best
   if t-last>=20:
    o=pts(t-20,t)
    if not joint or (len(o)>=140 and extent(o)<.05):return t,extent(o)
  return None,None
 cmp.append([i,q[0][1],q[z][1],replay(q)[0],replay(q[z:])[0],*replay(q[z:],True),replay(q[z:])[1]])
dump('comparison',cmp)
assert [r[0] for r in cmp[1:] if r[5]]==['4']
print('initial zeros',sum(r[1]==0 for r in cmp[1:]),'frontier',sum(r[1]==0 for r in cmp[1:-1]))
