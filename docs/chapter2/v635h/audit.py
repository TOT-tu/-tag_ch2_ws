"""Recheck local H receipts against immutable plan and original evidence after batch stop."""
from scripts.e2.v635_batch import *
from scripts.c4.check_and_reserve_run_identity import prestart_evidence
os.chdir(WORK)
reg=read(DEFAULT_REGISTRY)['reservations']
prior=read(WORK/'registry_before_H.json')['reservations']
assert reg[:len(prior)]==prior
added=reg[len(prior):]
assert added
next_slot=26
rows_out=[]
for idx,entry in enumerate([next(x for x in prior if x['run_id']==635062)]+added):
    n=entry['run_id']
    r=row_for(n-635000)
    slot=r.get('original_plan_index',r['plan_index'])
    if idx:
        assert slot==next_slot<=35
    p=Path(r['evidence_path'])
    e=p/'episode'
    assert entry==read(p.with_suffix('.identity.json'))['entry']
    assert entry['plan_key']==r['plan_key']
    receipt=WORK/(str(n)+'.v635a.json')
    record=dict(id=n,slot=slot,block=r['block_id'],method=r['method'],seed=r['seed'])
    if idx and n not in (635086,635027,635030) and not receipt.stat().st_size:
        if idx<len(added):
            assert prestart_evidence(r,p)==entry and added[idx]['recovery_of']==n
            record.update(episode_status='NOT_SENT')
        else:
            import re,gzip,hashlib
            assert n==635034 and not any(x['run_id']==635035 for x in reg)
            assert not (WORK/'635035.v635a.json').exists()
            trigger=read(e/'runtime_stop_trigger.json')
            assert trigger['episode_complete'] and trigger['reason']=='FRONTIER_EXHAUSTED'
            timeline=read(e/'runtime_stop_timeline.json')['events']
            start,=[t for t in timeline if t['kind']=='START_RESPONSE']
            assert start['accepted'] and timeline[-1]['kind']=='IDLE_CONFIRMED'
            log=(e/'frontier_explorer.log').read_text()
            accepted=re.findall(r'dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=(\w+)',log)
            closed=re.findall(r'dispatch_id=(\d+) NavigateToPose terminal_status=([456]) goal_uuid=(\w+)',log)
            assert len(set(accepted))==len(accepted)==10 and sorted(accepted)==sorted((i,u) for i,s,u in closed)
            c=read(e/'decision_navigation_closure_summary.json')['episode_completion']
            assert c['return_success'] and c['return_chain_complete'] and c['return_attempt_count']==1
            assert closed[-1]==(str(c['return_goal_dispatch_id']),'4',c['return_goal_uuid'])
            obs=read(e/'nav_diagnostic/observer_status.json')
            assert obs['status']=='PASS' and not obs['truncated'] and obs['dropped_count']==0
            assert read(e/'oracle_cleanup_status.json')['status']=='ORACLE_IDLE_CONFIRMED'
            trace=list(map(json.loads,(e/'process_cleanup_trace.jsonl').read_text().splitlines()))
            t=[x for x in trace if x['identity_file']=='metrics_collector_identity.json']
            assert [x['action'] for x in t if x['event']=='GRACE_EXPIRED']==['SIGINT','SIGTERM']
            assert t[-1]['action']=='SIGKILL' and t[-1]['event']=='EMPTY'
            last={x['identity_file']:x for x in trace}
            assert all(x['event'] in ('EMPTY','DRAINED') and all(m['state']=='Z' for m in x['members']) for x in last.values())
            assert 'absent_verified=true' in p.with_suffix('.cleanup.txt').read_text()
            m=e/'metrics'
            assert not any((m/file).exists() for file in ['collector_status.json','episode_boundary_events.jsonl',
                'episode_interval_metrics.json','episode_timeseries.csv','full_map_artifacts'])
            raw=(m/'rolling_latest/rolling_latest.int8.gz').read_bytes()
            assert hashlib.sha256(gzip.decompress(raw)).hexdigest()==read(m/'rolling_latest/rolling_latest.json')['data_sha256']
            assert 'COLLECTOR_EVIDENCE_MISSING' in read(m/'episode_metric_admission.json')['rejection_reasons']
            record.update(episode_status='HOLD',start='SENT_CONFIRMED',nav_terminal_count=len(closed),
                return_observed=True,reason='COLLECTOR_SIGKILL_MISSING_METRICS',coverage=None)
    else:
        verdict=review(r)
        if n in (635086,635027,635030):
            assert verdict['episode_status']==("SUCCESS" if n==635030 else "GLOBAL_BUDGET") and not receipt.stat().st_size
            next_slot+=1
        elif idx:
            assert read(receipt)==dict(command=command(r),**verdict)
            next_slot+=1
        else:
            assert verdict['episode_status']=='TIME_LIMIT_REACHED' and not receipt.stat().st_size
        record.update(**verdict,explore_s=None,return_s=None,coverage=None)
        if verdict['episode_status']=='SUCCESS':
            m=read(e/'metrics/episode_interval_metrics.json')
            d=read(p.with_suffix('.coverage_evaluation.json'))
            cover,=[x['indoor_map_coverage_percent'] for x in d['snapshots'] if x['name']=='exploration_end']
            record.update(explore_s=m['explore_time_s'],return_s=m['return_time_s'],coverage=cover,accepted=d['landmarks']['accepted'])
    rows_out.append(record)
Path(__file__).with_name('ledger.jsonl').write_text(''.join(json.dumps(x)+'\n' for x in rows_out))
