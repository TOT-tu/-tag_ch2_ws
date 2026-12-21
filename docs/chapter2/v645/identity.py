"""V6.45 engineering identities. Reference numbers only select an archived seed."""
from scripts.e2.formal_slot import row_for

REFERENCES = {645000+i+j:slot for i,slot in enumerate((12,30,32,50,25),1) for j in (0,5,10,15)}
MODE = 'FULL_PLANCOST_DA_DIRECTION_V1'


def reference(run_id, scene, alias, repetition, seed):
    slot = REFERENCES.get(int(run_id))
    if slot is None:
        raise ValueError('V645_ID')
    row = row_for(slot)
    if (scene, alias, int(repetition), int(seed), 'J') != (
            row['scene_id'], row['block_id'].split('-')[0],
            int(row['block_id'][-1]), row['seed'], row['method']):
        raise ValueError('V645_PAIR')
    return slot


def cold(root, n):
    import json
    p = root/str(n)
    e = p/'episode'
    summary = (e/'process_cleanup_summary.txt').read_text().splitlines()
    events = json.loads((e/'runtime_stop_timeline.json').read_text())['events']
    trace = [json.loads(l) for l in (e/'process_cleanup_trace.jsonl').read_text().splitlines()]
    last = {x['identity_file']:x for x in trace}
    return (all(x in summary for x in ['start_request_state=NOT_SENT',
            'cleanup_control_session=CONFIRMED','cleanup_benchmark_process=CONFIRMED','oracle_cleanup=NOT_APPLICABLE'])
        and ('stage_aborted=PRE_START_LIFECYCLE_FAIL' in summary or
             'get_state (timeout)' in (e/'benchmark.log').read_text())
        and not (e/'explorer_start.log').exists()
        and not any(f.stat().st_size for f in e.glob('metrics/episode_boundary_events.jsonl'))) and (
        [x['kind'] for x in events]==['SESSION_STARTED']
        and 'benchmark_process_identity.json' in last
        and all(x['event'] in ('EMPTY','DRAINED') and all(m['state']=='Z' for m in x['members']) for x in last.values())
        and 'absent_verified=true' in p.with_suffix('.cleanup.txt').read_text())


if __name__ == '__main__':
    import sys
    from pathlib import Path
    n = int(sys.argv[1])
    slot = reference(*sys.argv[1:])
    if n > 645010 and not cold(Path('/home/robot/TAG_CH2_V645/runs'),n-10):
        raise ValueError('BAD_PARENT')
    print(slot)
