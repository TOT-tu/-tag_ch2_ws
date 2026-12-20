"""Recheck local I receipts against immutable plan and original evidence after batch stop."""
from scripts.e2.v635_batch import *
from scripts.c4.check_and_reserve_run_identity import prestart_evidence
os.chdir(WORK)
reg=read(DEFAULT_REGISTRY)['reservations']
prior=read(WORK/'registry_before_I.json')['reservations']
assert reg[:len(prior)]==prior
added=reg[len(prior):]
assert [x["run_id"] for x in added]==list(range(635035,635041))
next_slot=35
rows_out=[]
for idx,entry in enumerate(added,1):
    n=entry['run_id']
    r=row_for(n-635000)
    slot=r.get('original_plan_index',r['plan_index'])
    assert slot==next_slot<=40
    p=Path(r['evidence_path'])
    e=p/'episode'
    assert entry==read(p.with_suffix('.identity.json'))['entry']
    assert entry['plan_key']==r['plan_key']
    receipt=WORK/(str(n)+'.v635a.json')
    record=dict(id=n,slot=slot,block=r['block_id'],method=r['method'],seed=r['seed'])
    if not receipt.stat().st_size:
        if idx<len(added):
            assert prestart_evidence(r,p)==entry and added[idx]['recovery_of']==n
            record.update(episode_status='NOT_SENT')
        else:
            record.update(episode_status='HOLD')
    else:
        verdict=review(r)
        assert read(receipt)==dict(command=command(r),**verdict)
        next_slot+=1
        t=[x for x in map(json.loads,(e/'process_cleanup_trace.jsonl').read_text().splitlines())
           if x['identity_file']=='metrics_collector_identity.json']
        assert t[0]['action']=='SIGINT' and t[-1]['event'] in ('DRAINED','EMPTY')
        assert all(x['action']=='SIGINT' and x['event']!='GRACE_EXPIRED' for x in t)
        duration=(t[-1]['monotonic_ns']-t[0]['monotonic_ns'])/1e6
        status=read(e/'metrics/collector_status.json')
        assert status['close_reason']=='SIGINT' and duration<8000
        for name in ['episode_boundary_associations.json','episode_boundary_events.jsonl',
                     'episode_timeseries.csv','episode_interval_metrics.json','full_map_artifacts/artifact_manifest.json']:
            assert (e/'metrics'/name).stat().st_size>0
        record.update(collector_ms=round(duration,3),samples=status['samples'])
        record.update(**verdict,explore_s=None,return_s=None,coverage=None)
        if verdict['episode_status']=='SUCCESS':
            m=read(e/'metrics/episode_interval_metrics.json')
            d=read(p.with_suffix('.coverage_evaluation.json'))
            cover,=[x['indoor_map_coverage_percent'] for x in d['snapshots'] if x['name']=='exploration_end']
            record.update(explore_s=m['explore_time_s'],return_s=m['return_time_s'],coverage=cover,accepted=d['landmarks']['accepted'])
    rows_out.append(record)
assert next_slot==41 and len(rows_out)==6
assert [x["id"] for x in rows_out if x["episode_status"]!="SUCCESS"]==[635036]
Path(__file__).with_name('ledger.jsonl').write_text(''.join(json.dumps(x)+'\n' for x in rows_out))
