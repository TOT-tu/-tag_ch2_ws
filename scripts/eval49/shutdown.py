"""Independent post-removal audit. Never override a failed launch."""
import re
import json
from contracts import read,require


def exits(e,probe=False,timeout=False,incomplete=False):
    events = [json.loads(s) for s in (e/'timeline.jsonl').read_text().splitlines()]
    def single(kind):
        matches = [v for v in events if v['kind']==kind and v.get('role')=='benchmark']
        require(len(matches)==1,kind)
        return matches[0]
    groups = [x for x in events if x['kind']=='REAP']
    require(len(groups)==len(read(e/'cleanup.json')['roles']) and all(x['empty'] for x in groups)
            and not read(e/'cleanup.json')['failed'],'RESIDUAL')
    require(single('REAP')['code']==0 and not (e/'early_gazebo_exit').exists(),'LAUNCH')
    require(read(e.parent/'removed.json')['id']==read(e.parent/'container.json')['id'],'REMOVE')
    log = (e/'benchmark.log').read_text(errors='replace')
    require('Caught exception in launch' not in log and 'Cannot shutdown a ROS adapter' not in log,'LAUNCH')
    bridge = single('BRIDGE_SIGINT')
    single('BRIDGE_EXITED')
    after = single('AFTER')
    require(after['action']=='SIGINT' and after['result']=='SENT','SIGNAL')
    alive = {m['pid']:m['start_ticks'] for m in after['members'] if m['state']!='Z'}
    prior = {m['pid']:m['start_ticks'] for m in bridge['members']}
    warnings = []
    for line in log.splitlines():
        if 'process has died' not in line:
            continue
        m = re.search(r'\[([\w.]+)-\d+\]: process has died \[pid (\d+), exit code (-?\d+),',line)
        require(m,'UNPARSED_EXIT')
        node,pid,code = m[1],int(m[2]),int(m[3])
        require(pid in alive and prior.get(pid)==alive[pid],'RUNTIME_DEATH')
        # Group SIGINT is addressed to every member, not just Gazebo.
        if code==-2:
            require(any(v['pid']==pid and v['pgid']==read(e/'benchmark.identity.json')['pgid']
                        for v in after['members']),'FOREIGN_PID')
            continue
        if node=='gazebo' and code==-15:
            label = line.split(']')[1].strip() + ']'
            require(read(e/'gazebo_seed.json')['pid']==pid and
                    f"{label}: sending signal 'SIGTERM' to process{label}" in log.split(line)[0],
                    'UNREQUESTED_TERM')
            warnings.append(dict(node=node,pid=pid,code=code))
            continue
        require((node,code) in [('async_slam_toolbox_node',-6),('collision_monitor',-11)],'UNKNOWN_EXIT')
        warnings.append(dict(node=node,pid=pid,code=code))
    if probe:
        require(not warnings,'PROBE_CHILD_EXIT')
        expected = {'benchmark','collector','observer'}
        if read(e/'request.json')['method']=='O12':
            expected.add('explorer')
        require({x['role'] for x in groups}==expected and [x['kind'] for x in events if x['kind'] in
                ('START_ATTEMPT','NOT_SENT')]==['NOT_SENT'],'PROBE_START')
        obs = read(e/'nav_diagnostic/observer_status.json')
        nav = e/'nav_diagnostic/navigate_status.jsonl'
        require(obs['flush_complete'] and not obs['truncated'] and
                obs['record_counts'].get('odom_pose.jsonl',0)>0 and
                not obs['record_counts'].get(nav.name,0) and
                not (e/'metrics/episode_boundary_events.jsonl').read_bytes().strip() and
                (not nav.exists() or not nav.read_bytes().strip()),'PROBE_ACTION')
    elif warnings or timeout or incomplete:
        require(any(x['kind']=='STOP_CONFIRMED' and x['monotonic_ns']<bridge['sent_ns'] for x in events),'STOP')
        files = ['actions.json','metrics/episode_boundary_events.jsonl','metrics/episode_interval_metrics.json',
                 'metrics/collector_status.json','metrics/episode_timeseries.csv',
                 'nav_diagnostic/observer_shutdown.json','nav_diagnostic/observer_status.json',
                 'nav_diagnostic/odom_pose.jsonl','nav_diagnostic/navigate_status.jsonl']
        base = 'metrics/full_map_artifacts/'
        files.append(base+'artifact_manifest.json')
        frames = ('first_after_start','exploration_end','return_succeeded','cleanup_final')
        if incomplete:
            frame = "exploration_end" if (e/base/"exploration_end.json").exists() else "terminal_failure_last_valid"
            frames = ("first_after_start",frame,"cleanup_final")
        if timeout:
            require(read(e/'request.json')['method']=='WFD' and
                    (e.parent/'container.log').read_text().strip().endswith('ValueError: WALL_TIMEOUT')
                    and read(e/'metrics/episode_interval_metrics.json')['measurement_status']=='NOT_MEASURED',
                    'NOT_TIMEOUT')
            files.remove('actions.json')
            frames = ('first_after_start','terminal_failure_last_valid','cleanup_final')
        for name in frames:
            files.extend([base+name+suffix for suffix in ('.json','.int8.gz')])
        require(all((e/f).stat().st_size>0 and (e/f).stat().st_mtime_ns<bridge['wall_ns']
                    for f in files),'LATE_FILE')
    return warnings
