from scripts.e2.v635_batch import *
import csv,collections,statistics
base=Path(__file__).resolve().parents[1]
dest=base/'v635l'
reg=read(DEFAULT_REGISTRY)['reservations']
results={}
for p in [base/('v635'+letter)/'ledger.jsonl' for letter in 'cdefghijkl']:
 for line in p.read_text().splitlines():
    d=json.loads(line)
    if d.get('start')=='NOT_SENT' or d.get('episode_status') in ('HOLD_PRESTART','NOT_SENT'):continue
    results[d['id']]=d
rows_out=[]
for n,d in results.items():
 r=row_for(n-635000)
 slot=r.get('original_plan_index',r['plan_index'])
 root=Path(r['evidence_path'])
 e=root/'episode'
 assert 'start_request_state=SENT_CONFIRMED' in (e/'process_cleanup_summary.txt').read_text()
 assert [x for x in reg if x['run_id']==n]==[read(root.with_suffix('.identity.json'))['entry']]
 assert d['method']==r['method'] and row_for(slot)['plan_key']==r['plan_key']
 events=read(e/'runtime_stop_timeline.json')['events']
 st,=[t for t in events if t['kind']=='START_RESPONSE']
 assert st['accepted']
 if d['episode_status']=='SUCCESS':
    m=read(e/'metrics/episode_interval_metrics.json')
    assert m['return_terminal_status']==4 and abs(d['explore_s']-m['explore_time_s'])<.001 and abs(d['return_s']-m['return_time_s'])<.001
    assert read(root.with_suffix('.coverage_evaluation.json'))['formal_coverage_qualification']==d['original']
 rows_out.append((slot,n,r['block_id'],r['method'],d['episode_status'],d.get('original'),d.get('explore_s'),d.get('return_s')))
assert sorted(x[0] for x in rows_out)==list(range(1,61))
print(collections.Counter(x[4] for x in rows_out),collections.Counter(x[5] for x in rows_out))
for method in 'OPADJ':
 data=[x for x in rows_out if x[3]==method]
 print(method,collections.Counter(x[4] for x in data),[round(statistics.median(x[k] for x in data if x[4]=='SUCCESS'),2) for k in (6,7)])
with (dest/'started.csv').open('w') as f:
 w=csv.writer(f,lineterminator='\n');w.writerow('slot run_id block method status original_coverage_qualification explore_s return_s'.split());w.writerows(sorted(rows_out))
for block in set(x[2] for x in rows_out):
 assert sorted(x[3] for x in rows_out if x[2]==block)==sorted('OPADJ')
assert len(set(x[2] for x in rows_out))==12
