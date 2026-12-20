from scripts.e2.v635_batch import *
reg=read(Path.home()/'TAG_CH2_RUN_ID_REGISTRY.json')['reservations']
assert not any(635026<=x['run_id']<=635030 for x in reg)
with Path(__file__).with_name('ledger.jsonl').open('w') as out:
 for r in rows(21,25):
    n=r['formal_run_id']
    p=Path(r['evidence_path'])
    e=p/'episode'
    assert [x for x in reg if x['run_id']==n]==[read(p.with_suffix('.identity.json'))['entry']]
    assert 'absent_verified=true' in p.with_suffix('.cleanup.txt').read_text()
    if n<635025:
        result=review(r)
        receipt=read(Path(str(n)+'.v635a.json'))
        assert all(receipt[k]==v for k,v in result.items())
        m=read(e/'metrics/episode_interval_metrics.json')
        d=read(p.with_suffix('.coverage_evaluation.json'))
        cover,=[x['indoor_map_coverage_percent'] for x in d['snapshots'] if x['name']=='exploration_end']
        result.update(explore_s=m['explore_time_s'],return_s=m['return_time_s'],coverage=cover,accepted=d['landmarks']['accepted'])
    else:
        s=(e/'process_cleanup_summary.txt').read_text()
        assert 'start_request_state=NOT_SENT' in s and 'stage_aborted=PRE_START_LIFECYCLE_FAIL' in s
        assert not (e/'frontier_explorer.log').exists()
        assert 'oracle_cleanup=NOT_APPLICABLE' in s
        status=read(e/'nav2_startup_failure.json')
        rounds=list(map(json.loads,(e/'persistent_lifecycle_gate.jsonl').read_text().splitlines()))
        assert len(rounds)==180 and not any(x['passed'] for x in rounds)
        assert 'failed to send response to /smoother_server/change_state' in (e/'benchmark.log').read_text().splitlines()[204]
        last={}
        for t in map(json.loads,(e/'process_cleanup_trace.jsonl').read_text().splitlines()):
            last[t['identity_file']]=t
        print([(k,t['event'],t['action'],[m['state'] for m in t['members']]) for k,t in last.items()])
        assert len(last)==2 and all(t['event'] in ('EMPTY','DRAINED') and all(m['state']=='Z' for m in t['members']) for t in last.values())
        result=dict(episode_status='HOLD_PRESTART',start='NOT_SENT',reason='PERSISTENT_LIFECYCLE_GATE_FAILED',counts=status['counts'],shutdown='SIGKILL_DRAINED')
    print(json.dumps(dict(id=n,method=r['method'],**result)),file=out)
