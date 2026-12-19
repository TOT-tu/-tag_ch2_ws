import json, csv, collections
from pathlib import Path
root=Path.home()/'TAG_CH2_V622/runs/B0J_87009/episode'
counts=collections.Counter()
with open('matrices.csv','w') as f:
 w=csv.writer(f, lineterminator='\n')
 w.writerow(['decision','batch','submitted','discarded','reason'])
 for i in range(1,21):
  d,t=[json.loads((root/f'decision_{i}{suffix}.json').read_text()) for suffix in ('','_traces')]
  q=d['submitted_queries']
  assert i==d['decision_id']==t['decision_id']
  assert q==t['submitted_q']==len(t['query_diagnostics'])
  assert all(a['action_terminal_confirmed'] is True for a in t['query_diagnostics'])
  r=d['reason']
  k='completed' if r.startswith('COMPLETED:') else 'rolling' if 'ROLLING_VALIDITY_STRUCTURAL_INVALID' in r else 'geometry' if 'GEOMETRY_REBUILD_REQUIRED' in r else None
  assert k and d['discarded_query_count']==t['discarded_query_count']==(0 if k=='completed' else q)
  counts[k]+=q
  w.writerow([i,d['batch_id'],q,d['discarded_query_count'],r])
print(counts,sum(counts.values()))
assert counts=={'completed':186,'rolling':22,'geometry':14}
