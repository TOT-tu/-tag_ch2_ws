from pathlib import Path as P
import math,collections,csv,json,zipfile,gzip,re,hashlib
H=P.home();out=P(__file__).parent
z=zipfile.ZipFile(next((H/'TAG_CH2_V656_THESIS_BUNDLE').glob('*.zip')))
idx={r['run_id']:r for r in csv.DictReader(z.read('03_plot_trajectories_and_maps/trajectory_index.csv').decode().splitlines())}
def save(p,rs):
 with (out/p).open('w') as f:
  w=csv.DictWriter(f,fieldnames=rs[0]);w.writeheader();w.writerows(rs)
def read(p):return json.loads(p.read_bytes())
def yaw(q):
 x,y,z,w=q;return math.atan2(2*(w*z+x*y),1-2*(y*y+z*z))
def rot(a,x,y):return math.cos(a)*x-math.sin(a)*y,math.sin(a)*x+math.cos(a)*y
checks=[];fields=collections.Counter();anchors=[];nav=[];summary=[];counts=collections.Counter();keys=set();others=set()
for batch in ('650','653','655'):
 for root in sorted((H/('TAG_CH2_V'+batch)/'runs').glob('*')):
  if not (root/'receipt.json').is_file():continue
  r=read(root/'receipt.json')
  if r.get('starts')!=1:continue
  n=root.name;e=root/'episode';d=e/'metrics/full_map_artifacts';q=r['request'];base=dict(run_id=n,block=q['block'],method=q['method'])
  f=e/'nav_diagnostic/navigate_feedback.jsonl';nf=0
  for line in f.open():
   v=json.loads(line);nf+=1;fields.update(v['payload'].keys())
   assert 'current_pose' not in line and 'position' not in line
  ts=read(d/'numeric_tf_samples.json');assert ts['run_id']==q['episode_id']
  samples=ts['samples'];counts.update(samples.keys())
  for p in e.rglob('*'):
   if p.is_file() and re.search('tf|odom|pose|truth|traj|bag|mcap|db3|world',p.name):others.add(p.name)
  for l in (e/'timeline.jsonl').open():
   event=json.loads(l)
   if event['kind']=='POSE_SAMPLE':keys.update(event)
  log=(e/'benchmark.log').read_text(errors='replace')
  loc=re.findall(r'\[([0-9]+\.[0-9]+)\] \[bt_navigator\]: Begin navigating from current location \(([-.0-9]+), ([-.0-9]+)\)',log)
  summary.append(dict(base,selected=int(n in idx),feedback=nf,tf_pairs=len(samples),bt_starts=len(loc),bags=len([p for p in root.rglob('*') if p.suffix in ('.mcap','.db3','.bag')]),tf_labels='|'.join(samples)))
  if n not in idx:continue
  frame=r['frame'];meta=read(d/(frame+'.json'));grid=gzip.decompress((d/(frame+'.int8.gz')).read_bytes());assert hashlib.sha256(grid).hexdigest()==meta['data_sha256']
  def cell(x,y):
   x,y=rot(-yaw(meta['origin_orientation_xyzw']),x-meta['origin_position_xyz'][0],y-meta['origin_position_xyz'][1])
   i,j=math.floor(x/meta['resolution_m']),math.floor(y/meta['resolution_m'])
   if not(0<=i<meta['width'] and 0<=j<meta['height']):return 'outside'
   v=grid[j*meta['width']+i]
   return 'free' if v==0 else 'unknown' if v==255 else 'occupied' if v==100 else 'intermediate'
  static=samples[frame]['map_to_odom'];theta=yaw(static['rotation_xyzw']);dx,dy=static['translation_xyz'][:2]
  rr=csv.DictReader(z.read(idx[n]['folder']+'/odom.csv').decode().splitlines())
  cc=collections.Counter()
  for row in rr:
   x,y=rot(theta,float(row['x']),float(row['y']))
   cc[cell(x+dx,y+dy)]+=1
  checks.append(dict(base,frame=frame,**{k:cc[k] for k in ['free','occupied','unknown','outside','intermediate']}))
  od={v["header_stamp_ns"]:v["payload"]["position"] for v in map(json.loads,(e/"nav_diagnostic/odom_pose.jsonl").open())}
  for label,t in sorted(samples.items(),key=lambda kv:kv[1]['odom_to_base']['stamp_ns']):
   a,b=t['map_to_odom'],t['odom_to_base'];assert (a['parent'],a['child'],b['parent'],b['child'])==('map','odom','odom','base_footprint')
   ang=yaw(a['rotation_xyzw']);tx,ty=a['translation_xyz'][:2];x,y=rot(ang,*b['translation_xyz'][:2]);x+=tx;y+=ty
   ts=b['stamp_ns'];pos=od.get(ts);err=math.dist([pos["x"],pos["y"]],b["translation_xyz"][:2]) if pos else None
   anchors.append(dict(base,exact_odom_tf_xy_error_m=err,label=label,status=t['status'],map_odom_s=a['stamp_ns']/1e9,odom_base_s=b['stamp_ns']/1e9,skew_s=(a['stamp_ns']-b['stamp_ns'])/1e9,tx=tx,ty=ty,tf_yaw_rad=ang,approx_map_x=x,approx_map_y=y,approx_yaw_rad=math.remainder(ang+yaw(b['rotation_xyzw']),2*math.pi),frame=frame,cell=cell(x,y)))
  for stamp,x,y in loc:nav.append(dict(base,log_time_s=stamp,x=x,y=y,frame=frame,cell_if_map=cell(float(x),float(y))))
print(fields,counts,keys,others)
for subset in (summary,[s for s in summary if s['selected']]):
 print(len(subset),collections.Counter(s['run_id'][:3] for s in subset),sum(s['feedback'] for s in subset),sum(s['bags'] for s in subset),collections.Counter(s['tf_pairs'] for s in subset))
print('TF',len(anchors),collections.Counter(a['cell'] for a in anchors),collections.Counter(a['status'] for a in anchors),max(abs(a['skew_s']) for a in anchors))
print('BT',len(nav),collections.Counter(a['cell_if_map'] for a in nav))
assert len(summary)==162 and len(set(a['run_id'] for a in anchors))==35
save('inventory.csv',summary);save('tf_anchors.csv',anchors);save('bt_starts.csv',nav)

save('static_check.csv',checks)
print('static', {k:sum(r[k] for r in checks) for k in ['free','occupied','unknown','outside','intermediate']})
print([x for x in checks if x['occupied'] or x['unknown'] or x['outside']])

import statistics
for lab in ['intermediate_30s','intermediate_60s','exploration_end','return_succeeded']:
 errors=[r['exact_odom_tf_xy_error_m'] for r in anchors if r['label']==lab and r['exact_odom_tf_xy_error_m'] is not None]
 if errors:print(lab,len(errors),statistics.median(errors),max(errors))
