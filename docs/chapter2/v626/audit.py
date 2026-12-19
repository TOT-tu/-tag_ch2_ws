from pathlib import Path
import json,csv,collections,hashlib
out=[]
for run,stage,n in [(87009,622,20),(87011,625,19)]:
 root=Path.home()/f'TAG_CH2_V{stage}'
 d=root/f'runs/B0J_{run}/episode'
 hashes={s[1]:s[0] for x in (root/'runs.sha256').read_text().splitlines() if len(s:=x.split(None,1))==2}
 def read(f):
  b=f.read_bytes()
  assert hashlib.sha256(b).hexdigest()==hashes[str(f.relative_to(root))]
  return json.loads(b)
 for i in range(1,n+1):
  a,t=[read(d/f'decision_{i}{s}.json') for s in ('','_traces')]
  cc=t['currency_diagnostics']
  c=sorted(cc,key=lambda x:x['steady_offset_from_freeze_ns'])
  assert all(x['decision_id']==a['decision_id']==t['decision_id']==i and x['batch_id']==a['batch_id'] for x in c)
  def g(x,k):return tuple(x[k+'_geometry'][f] for f in ('width','height','origin_x','origin_y'))
  def frozen(x):return g(x,'frozen_occupancy'),g(x,'frozen_cost')
  o,b=frozen(c[0]);assert all(frozen(x)==(o,b) for x in c)
  hard=next((x for x in c if x['decision_hard_invalid']),None)
  lost=a['discarded_query_count']
  assert lost==t['discarded_query_count'] and a['submitted_queries']==len(t['query_diagnostics'])
  assert all(x['action_terminal_confirmed'] for x in t['query_diagnostics'])
  def ms(x):return round(x['steady_offset_from_freeze_ns']/1e6,3) if x else None
  event=next((x for x in c if x['geometry_incompatible']),None)
  change=next((x for x in c if x['after_cost_receive']!=c[0]['after_cost_receive']),None)
  r=event or c[-1]
  prev=max((ms(x) for x in c if event and ms(x)<ms(event) and not x['geometry_incompatible']),default=None)
  out.append(dict(run=run,D=i,M=a['candidate_count'],q=a['submitted_queries'],lost=lost,mismatch=int(o!=b),replaced=cc[0]['observation_sequence']!=1,hard_ms=ms(hard),geometry_ms=ms(event),cost_receive_change_ms=ms(change),latest_ms=ms(c[-1]),occ=o,cost=b,observed_occ=g(r,'current_occupancy'),observed_cost=g(r,'current_cost'),last_clear_ms=prev,published_rejection=a['publish_stage_rejected']))
with open('timing.csv','w') as f:
 w=csv.DictWriter(f,fieldnames=list(out[0]),lineterminator='\n');w.writeheader();w.writerows(out)
for x in out:
 if x['lost'] or x['mismatch'] or x['hard_ms']:
  print(*list(x.values())[:11], 'O' if x['occ']!=x['observed_occ'] else '-', 'C' if x['cost']!=x['observed_cost'] else '-')
for group in [lambda x:True,lambda x:x['M']==4]:
 for v in (0,1):
  z=[x for x in out if group(x) and x['mismatch']==v]
  print('mismatch',v,len(z),sum(bool(x['lost']) for x in z),sum(x['lost'] for x in z))
assert len(out)==39 and sum(x['lost'] for x in out)==78
assert all(bool(x['lost'])==(x['geometry_ms'] is not None)==(x['hard_ms'] is not None) for x in out)
for k in ('occ','cost'):
 z=[x for x in out if x['lost'] and x[k]!=x['observed_'+k]]
 print(k,len(z),sum(x['lost'] for x in z),sum(x['observed_cost']==x['occ'] for x in z))
for limit in (100,200,300,400,450,500,600,850):
 z=[x for x in out if x['mismatch'] and x['lost'] and x['geometry_ms']<=limit]
 print(limit,len(z),sum(x['lost'] for x in z),sum(x['observed_cost']==x['occ'] for x in z))
for r in out:
 if r['lost']:
  assert (r['occ']!=r['observed_occ']) != (r['cost']!=r['observed_cost'])
  print(r['run'],r['D'],r['last_clear_ms'],r['geometry_ms'])
