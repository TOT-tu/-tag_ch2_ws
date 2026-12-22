"""Classify only after removal. Any inconsistent evidence raises and stops scheduling."""
import hashlib
from contracts import read,require,limits,CONFIG,METHODS


def verify_map_identity(e,r,env,identity):
    original = (e/'request.json').read_bytes()
    copied = (e/'episode_request.json').read_bytes()
    legacy = (r['run_id']==650001 and
              hashlib.sha256(original).hexdigest()=='8ecb8bba3cab06744f137bc07e4f2c7e65440723e5a738ed4e4dc43a31805218' and
              hashlib.sha256(copied).hexdigest()=='e043bd778d6cdc4ff4fed826cbebc7c2908c37a96a031a1468477dd24a2b6fb8')
    require(original==copied or legacy,'MAP_IDENTITY')
    source = e/'episode_request.json'
    require(read(source)==r and not identity["errors"] and identity["source_identity"]==dict(
            algorithm_runtime_sha=env["algorithm"],explorer_runtime_sha=env["explorer"],
            episode_request_sha256=hashlib.sha256(source.read_bytes()).hexdigest()),"MAP_IDENTITY")


def cleanup(folder,r):
    from audit import rows
    e = folder/'episode'
    removed = read(folder/'removed.json')
    require(removed['status']=='exited' and removed['id']==read(folder/'container.json')['id'],'REMOVE')
    require(read(e/'request.json')==r,'REQUEST')
    log = rows(e/'timeline.jsonl')
    groups = [v for v in log if v['kind']=='REAP']
    closed = read(e/'cleanup.json')
    require(not closed['failed'] and groups and all(g['empty'] and g['code'] in (0,-2,130) for g in groups)
            and sorted(g['role'] for g in groups)==sorted(closed['roles'])==
            sorted(v['role'] for v in log if v['kind']=='LAUNCH'),'CLEANUP')
    return log


def cold(folder,r):
    e = folder/'episode'
    log = cleanup(folder,r)
    kinds = [x['kind'] for x in log]
    require('START_ATTEMPT' not in kinds and not (e/'prestart_start_gate_audit.json').exists()
            and not (e/'actions.json').exists() and not (e/'result.json').exists(),'START_UNCERTAIN')
    error, = [x for x in log if x['kind']=='EXCEPTION']
    roles = set(read(e/'cleanup.json')['roles'])
    require('benchmark' in roles and (('COLD_BOOT' in kinds and 'READY_STACK' not in kinds and
            roles=={'benchmark'} and error['error'] in ('CalledProcessError','TimeoutExpired','TimeoutError'))
            or error['message'].startswith(('PARAMETER_READ_TIMEOUT:', 'WAIT_TIMEOUT_discovered',
                                           'WAIT_TIMEOUT_refreshed','NON_READ_RPC_ERROR'))),'NOT_COLD')
    nav = e/'nav_diagnostic'
    for f in [nav/'navigate_status.jsonl',nav/'navigate_feedback.jsonl',e/'metrics/episode_boundary_events.jsonl']:
        require(not f.exists() or not f.read_bytes().strip(),'ACTION_UNCERTAIN')
    require('Begin navigating' not in (e/'benchmark.log').read_text(errors='replace') and
            not (e/'control.json').exists() and not list(e.glob('decision_*.json')),'ACTION_UNCERTAIN')
    if roles!={'benchmark'}:
        obs = read(nav/'observer_status.json')
        require(obs['status']=='PASS' and obs['flush_complete'] and not obs['truncated'] and
                not obs['costmap_truncated'] and not obs['dropped_count'] and
                obs['record_counts'].get('odom_pose.jsonl',0)>0 and
                not obs['record_counts'].get('navigate_status.jsonl') and
                (e/'metrics/episode_boundary_events.jsonl').exists(),
                'OBSERVER')
        if 'me' in roles:
            require('ME_SUBMIT' not in (e/'me.log').read_text(),'ACTION_UNCERTAIN')
    return dict(request=r,state='COLD',starts=0,error=error)


def endpoint(reg,pct,returned):
    if not returned:
        return 'FAIL'
    if reg!='PASS':
        return 'NOT_VERIFIED'
    return 'PASS' if pct>=CONFIG['roi_min_percent'] else 'FAIL'


def evaluate(folder,r):
    from audit import audit,rows,terminals
    from shutdown import exits
    from pilot_roi import coverage
    from scripts.e2.v635_calibrate import grade
    e = folder/'episode'
    log = cleanup(folder,r)
    result = read(e/'result.json')
    ep = r['episode_id']
    why = result['reason']
    require(result['episode_id']==ep and why in ('EMPTY_VALID','ALL_BLACKLISTED','WALL_TIMEOUT','RETURN_FAILED'),'RESULT')
    start,end,stop = [x for x in log if x['kind'] in ('START_ATTEMPT','END','STOP_CONFIRMED')]
    require([start['kind'],end['kind'],stop['kind']]==['START_ATTEMPT','END','STOP_CONFIRMED'] and
            end['reason']==why and start['monotonic_ns']<=end['monotonic_ns']<=stop['monotonic_ns'],'START_STOP')
    seed = read(e/'gazebo_seed.json')
    cmd = ' '.join(seed['cmd']).split()
    require(seed['episode_id']==ep and cmd.count('--seed')==1 and cmd[cmd.index('--seed')+1]==str(r['seed']),'SEED')
    gate = read(e/'prestart_start_gate_audit.json')
    params = read(e/'prestart_parameter_readback.json')
    obs = read(e/'nav_diagnostic/observer_status.json')
    require(obs['episode_id']==ep and obs['output_complete'] and not obs['truncated']
            and not obs['costmap_truncated'] and not obs['dropped_count'],'OBSERVER')
    identity = read(e/"metrics/full_map_artifacts/artifact_manifest.json")
    env, = [x for x in log if x["kind"]=="ENV"]
    verify_map_identity(e,r,env,identity)
    require(gate['episode_id']==params['episode_id']==ep and params['status']=='PASS' and
            gate['readback_completed_monotonic_ns']<=gate['start_attempted_monotonic_ns']<=start['monotonic_ns'],'GATE')
    incomplete = why in ('WALL_TIMEOUT','RETURN_FAILED')
    warnings = exits(e,incomplete=incomplete)
    if not incomplete:
        data = audit(e,r)
    else:
        require(obs['status']=='PASS' and obs['flush_complete'] and not obs['truncated'] and
                not obs['costmap_truncated'] and obs['dropped_count']==0,'OBSERVER')
        actions = terminals(e,ep,limits(r)['nav_limit'])
        require(actions==read(e/'actions.json'),'TERMINALS')
        events = rows(e/'metrics/episode_boundary_events.jsonl')
        require([x['event'] for x in events] in (['EXPLORATION_STARTED'],
                ['EXPLORATION_STARTED','FRONTIER_EXHAUSTED'],['EXPLORATION_STARTED','ALL_BLACKLISTED'])
                and all(x['episode_id']==ep for x in events),'BOUNDARY')
        require(read(e/'metrics/collector_status.json')['status']=='PASS','COLLECTOR')
        if 'online' in METHODS[r['method']]:
            require(read(e/'oracle_cleanup_status.json')['status']=='ORACLE_IDLE_CONFIRMED','ORACLE')
        if why=='WALL_TIMEOUT':
            require(end['monotonic_ns']-gate['gate_completed_monotonic_ns']>=limits(r)['wall_s']*10**9,'EARLY_TIMEOUT')
        else:
            require(len(events)==2 and list(actions.values())[-1]==6,'RETURN_FAILED')
        data = dict(request=r,reason=why,actions=len(actions),starts=1)
    roi = coverage(e)
    frame = 'exploration_end' if 'exploration_end' in roi['frames'] else 'terminal_failure_last_valid'
    require(incomplete or frame=='exploration_end','END_MAP')
    v = roi['frames'][frame]
    original = v['registration']
    primary = grade(original,CONFIG['p95_m'])
    black = any(x['event']=='ALL_BLACKLISTED' for x in rows(e/'metrics/episode_boundary_events.jsonl'))
    attempts = None
    if METHODS[r['method']]['adapter']=='native':
        attempts = (e/'explorer.log').read_text().count('Return-to-start goal accepted')
    elif why!='WALL_TIMEOUT':
        attempts = sum(x['kind']=='SUBMIT' for x in log)-sum(
            x['kind']=='WFD_SELECTION' and x['state']=='DISPATCH' for x in log)
    if not incomplete:
        require(attempts and attempts>0,'RETURN_ATTEMPTS')
    return dict(data,state='RECORDED',warning=warnings,frame=frame,registration=primary,
                return_attempts=attempts,returned=not incomplete,
                first_return=not incomplete and attempts==1,
                task_wall_s=(end['monotonic_ns']-start['monotonic_ns'])/1e9,
                wfd_selection_s=sum(x['elapsed_ns'] for x in log if x['kind']=='WFD_SELECTION')/1e9
                    if r['method']=='WFD' else None,
                sensitivity=original['status'],roi=v['percent'],blacklisted=black,
                algorithm_outcome='FAIL' if incomplete or black else 'COMPLETED',
                endpoint=endpoint(primary['status'],v['percent'],not incomplete))
