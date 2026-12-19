from pathlib import Path as P
import json, csv, re, itertools, math, statistics
root=P.home()/'TAG_CH2_V622'
e=root/'runs/B0J_87009/episode'
def read(p):return json.loads(p.read_bytes())
def save(f,rows):
 with open(f+'.csv','w') as out:csv.writer(out,lineterminator='\n').writerows(rows)
def dec(i):return read(e/f'decision_{i}.json')
def xy(o):return o['x'],o['y']
def pool(i):return dec(i)['candidate_pool_pre_truncation']
def goal(c):return xy(c['goal_point'])
clock=[['run','dispatch','grid_ns','now_ns','ahead_ms','tf_ns','status']]
for r,i in [('V619',87007),('V622',87009)]:
 parent=P.home()/('TAG_CH2_'+r)/'runs'/('B0J_'+str(i))/'episode'
 l=(parent/'frontier_explorer.log').read_text()
 for line in l.splitlines():
  if 'FRONTIER_GRID_CHECK phase=active' not in line or 'LOCAL_GRID_STALE_OR_FUTURE' not in line:continue
  v=dict(re.findall(r'(\w+)=(\S+)',line));k=v['current_dispatch']
  u=re.search('dispatch_id='+k+r' NavigateToPose goal accepted goal_uuid=(\w+)',l)[1]
  assert 'dispatch_id='+k+' NavigateToPose terminal_status=5 goal_uuid='+u in l
  assert re.search('PREEMPTION_EVALUATED dispatch_id='+k+r' .*cancel_reason=LOCAL_GRID_STALE_OR_FUTURE',l)
  clock.append([i,k,v['grid_ns'],v['now_ns'],(int(v['grid_ns'])-int(v['now_ns']))/1e6,v['tf_ns'],5])
save('clock',clock);print(clock)
param={x['name']:x['actual_value'] for a in read(e/'prestart_parameter_readback.json')['parameter_results'].values() for x in a}
print(param['relative_cost_slack'],param['orientation_weight'])
perms=[['decision','horizon','order_pool','cost','physical_m']]
cands=[['decision','pool','source','x','y','straight','robot_edge','fixed_first','in_band','score','chosen']]
for i in [14,17,18]:
 d=dec(i);t=read(e/f'decision_{i}_traces.json')
 a={(v['source'],v['target']):v for v in t['query_trace']}
 p={v['pooled_candidate_id']:v for v in pool(i)['valid_candidates'] if v['admitted_to_pool']}
 assert len(a)==len(p)**2 and all(x['admission_accepted'] and x['original_b3_status']=='SUCCESS' for x in a.values())
 def total(s,k='cost_after'):return sum(a[z][k] for z in zip((0,)+s,s))
 for h in range(len(p),2,-1):
  options=sorted((total(s),s) for s in itertools.permutations(p,h))
  for cost,s in options:perms.append([i,h,'-'.join(map(str,s)),cost,total(s,'physical_path_length_m')])
  print(i,h,[(round(v,4),s) for v,s in [min(tup for tup in options if tup[1][0]==k) for k in p]])
  if h!=3:continue
  for f in t['first_goal_scores']:
   k=f['first'];c=p[k];best=min(v for v,s in options if s[0]==k)
   assert abs(best-f['fixed_first_cost'])<.0002 and (best<=options[0][0]*(1+param['relative_cost_slack']))==f['in_cost_band']
   cands.append([i,k,c['source_index'],*goal(c),c['euclidean_distance_m'],a[0,k]['cost_after'],best,f['in_cost_band'],f['combined_score'],c['source_index']==d['selected_source_index']])
  assert p[max((v['combined_score'],v['first']) for v in t['first_goal_scores'] if v['in_cost_band'])[1]]['source_index']==d['selected_source_index']
save('routes',perms);save('choices',cands)
area=[['decision','x','y','size','rank','in_pool','distance']]
ref=goal(pool(14)['valid_candidates'][0])
for i in range(14,19):
 c=min(pool(i)['valid_candidates'],key=lambda c:math.dist(ref,goal(c)))
 area.append([i,*goal(c),c['frontier_size'],c['sorted_rank'],c['admitted_to_pool'],c['euclidean_distance_m']])
save('area',area);print(area)
odom=[(v['latest_clock_ns']/1e9,*xy(v['payload']['position'])) for v in map(json.loads,(e/'nav_diagnostic/odom_pose.jsonl').read_text().splitlines()) if v['record_validity']=='VALID']
for start,end in [(71.86,103.85),(71.86,117.54),(103.85,117.54)]:
 pts=[v[1:] for v in odom if start<=v[0]<=end]
 print(start,end,len(pts),pts[0],pts[-1],sum(math.dist(x,y) for x,y in zip(pts,pts[1:])))
scan=[['D','selected','best3','best4','forced4_actual_first','premium','outside10pct']]
for i in range(1,21):
 d=dec(i)
 if d['status']!=1 or pool(i)['pooled_count_m']!=4:continue
 t=read(e/f'decision_{i}_traces.json')
 a={(v['source'],v['target']):v for v in t['query_trace'] if v['admission_accepted'] and v['original_b3_status']=='SUCCESS'}
 k=next(c['pooled_candidate_id'] for c in pool(i)['valid_candidates'] if c['source_index']==d['selected_source_index'])
 def options(h):
  return sorted((total(s),s) for s in itertools.permutations(range(1,5),h) if all(z in a for z in zip((0,)+s,s)))
 assert d['solved_horizon']==3
 b=options(3)[0];r=options(4)
 if r and any(z[1][0]==k for z in r):
  z=min(x for x,y in r if y[0]==k);scan.append([i,k,b[1],r[0][1],z,z-r[0][0],z>1.1*r[0][0]])
 else:scan.append([i,k,b[1],r[0][1] if r else 'NA','NA','NA','NA'])
save('scan',scan)
for i in (14,18):
 pr=xy(pool(i)['robot_position'])
 c=next(c for c in pool(i)['valid_candidates'] if c['source_index']==dec(i)['selected_source_index'])
 print('map',i,pr,'to',goal(c))
assert len(clock)==4 and all(x[4:6]==[10.0,'0'] for x in clock[1:])
assert len(scan)==11 and [x[0] for x in scan[1:] if x[-1] is True]==[14,15,16]
for i in (14,17,18):
 a=[x for x in perms if x[0]==i]
 assert all(abs(x[3]-x[4])<1e-6 for x in a)
print('orders',len(perms)-1)
for i in range(1,21):
 d=dec(i)
 if d['status']!=1:continue
 t=read(e/f'decision_{i}_traces.json')
 assert t['decision_id']==d['decision_id']==i and t['batch_id']==d['batch_id'] if 'batch_id' in t else t['decision_id']==d['decision_id']==i
 assert t['solved_horizon']==d['solved_horizon']
 assert {v['candidate_id']:v['source_index'] for v in t['frozen_candidates']}=={c['pooled_candidate_id']:c['source_index'] for c in pool(i)['valid_candidates'] if c['admitted_to_pool']}
print('frozen mapping verified')
