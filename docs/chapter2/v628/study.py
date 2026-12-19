import csv,json,math,re,statistics,collections,sys
from pathlib import Path
p=Path(sys.argv[1]);e=p/'episode'
def j(x):return json.loads(x.read_bytes())
def write(name,rows):
 with open(name+'.csv','w') as f:
  w=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator='\n');w.writeheader();w.writerows(rows)
log=(e/'frontier_explorer.log').read_text()
def matches(regex):
 return [(float(m[1]),m[2]) for m in re.finditer(r'\[(\d+\.\d+)\].*?('+regex+r')',log)]
starts=matches('TAG_CH2 decision requested;')
ends=matches(r'FRONTIER_GRID_CHECK phase=selected decision=\d+|TAG_CH2 decision cancelled: MAP_REBUILD_REQUIRED: .*')
print('requests/ends',len(starts),len(ends))
ds=sorted(int(x.stem[9:]) for x in e.glob('decision_*.json') if x.stem[9:].isdigit())
assert len(ds)==len(starts)==len(ends)>0
offset=None
if Path('anchors.csv').exists():
 anchors=[tuple(map(int,r)) for r in csv.reader(open('anchors.csv'))]
 diffs=[(w-(a+b)/2)/1e9 for a,w,b in anchors if b-a<1000000]
 offset=statistics.median(diffs)
 print('clock offset range ms',round(1000*(max(diffs)-min(diffs)),3))
 od=[]
 for l in open(e/'nav_diagnostic/odom_pose.jsonl'):
  x=json.loads(l)
  if x['record_validity']=='VALID':
   v=x['payload'];pos=v['position']
   od.append((x['receive_monotonic_ns']/1e9+offset,x['latest_clock_ns']/1e9,pos['x'],pos['y'],v['twist']['angular_z']))
def motion(a,b):
 pts=[x for x in od if a<=x[0]<=b] if offset else []
 r=dict(samples=len(pts),sim_span=None,odom_m=None,turn_rad=None)
 if len(pts)>1:
  pairs=list(zip(pts,pts[1:]))
  r.update(sim_span=round(pts[-1][1]-pts[0][1],3),odom_m=round(sum(math.dist(x[2:4],y[2:4]) for x,y in pairs),4),turn_rad=round(sum(abs(x[4])*(y[1]-x[1]) for x,y in pairs),4))
 return r
def geo(c,k):
 g=c[k+'_geometry']
 return f"{g['width']}x{g['height']}@{g['origin_x']},{g['origin_y']}"
rows=[];groups=[];begin=0;terms=collections.Counter()
for n,i in enumerate(ds):
 d,t=[j(e/f'decision_{i}{u}.json') for u in ('','_traces')]
 a=starts[n][0];b,label=ends[n]
 assert a<b and (n+1==len(ds) or b<starts[n+1][0])
 q=d['submitted_queries'];di=t['query_diagnostics']
 assert i==d['decision_id']==t['decision_id'] and q==t['submitted_q']==len(di)==len({x['query_id'] for x in di})
 assert all(x['action_terminal_confirmed'] for x in di) and not d['submission_uncertain_query_count']
 terms.update(x['raw_action_terminal'] for x in di)
 rejected=d['publish_stage_rejected']
 if rejected:assert d['core_selected'] and d['reason'].endswith('FINAL_PUBLISH_MAP_REBUILD_REQUIRED')
 ok=d['reason'].startswith('COMPLETED:') and not rejected
 assert label.endswith('decision='+str(i)) if ok else d['reason'] in label
 assert d['discarded_query_count']==t['discarded_query_count']==(0 if ok else q)
 cs=sorted(t['currency_diagnostics'],key=lambda x:x['steady_offset_from_freeze_ns'])
 assert all(x['decision_id']==i and x['batch_id']==d['batch_id'] for x in cs)
 c=next((v for v in cs if v['decision_hard_invalid']),cs[-1])
 dropped=t['dropped_currency_observation_count'];assert bool(dropped)==t['currency_diagnostics_truncated']
 flags='|'.join(k for k,v in c.items() if v is True and k.endswith(('changed','incompatible','missing')))
 g={k:geo(c,k) for k in ('frozen_occupancy','current_occupancy','frozen_cost','current_cost')}
 rows.append(dict(id=i,batch=d['batch_id'],M=d['candidate_count'],submitted=q,lost=d['discarded_query_count'],status='ok' if ok else 'PUBLISH_REJECTED' if rejected else d['reason'].split(':')[3],wall_s=round(b-a,4),start=a,end=b,dropped=dropped,observed_check=c['event'],hard=c['decision_hard_invalid'],offset_ms=round(c['steady_offset_from_freeze_ns']/1e6,3),flags=flags,**g,**motion(a,b)))
 if ok:
  z=rows[begin:]
  groups.append(dict(first=z[0]['id'],last=i,rebuilds=len(z)-1,lost=sum(r['lost'] for r in z),wall_s=round(b-z[0]['start'],4),before_final_s=round(a-z[0]['start'],4),**motion(z[0]['start'],b)))
  begin=n+1
write('matrices',rows);write('windows',groups)
print(terms,collections.Counter(x['status'] for x in rows),'lost',sum(x['lost'] for x in rows))
for g in groups:
 if g['rebuilds']:print(g)
print('sync',collections.Counter(v.split(' result=')[-1] for v in log.splitlines() if ' initial_now_ns=' in v))
