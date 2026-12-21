"""Pilot-only host driver. Formal matrix remains read-only."""
import argparse
import fcntl
import json
import os
from pathlib import Path
import shutil
import subprocess as sp
import sys
import time
from contracts import D,IMAGE,plan,validate_request,completed,require,read
from audit import audit
from contracts import probe,wfd_recovery,wfd_probe,wfd_trial,remaining_trials
from shutdown import exits

ROOT = D.parents[1]
sys.path.insert(0,str(ROOT))
from scripts.c4.check_and_reserve_run_identity import reserve,DEFAULT_REGISTRY

H = Path.home()
WORK = H/'TAG_CH2_V649'
RUNS = WORK/'runs'
LOCK = H/'TAG_CH2_V645'
SETUP = '''set -e
umask 022
source /opt/ros/jazzy/setup.bash
source /opt/benchmark_ws/install/setup.bash
source /validation/install/setup.bash
source /work/install/local_setup.bash
export PYTHONPATH=/src:/verified:$PYTHONPATH
export PYTHONDONTWRITEBYTECODE=1
'''
PROBE = '''id
glxinfo -B
touch /episode/write_probe
chown 1000:1000 /episode/write_probe
python3 -c "import episode, adapters, nav2_wfd.wavefront_frontier"
test "$(ros2 pkg prefix frontier_exploration_ros2)" = /validation/install/frontier_exploration_ros2
test "$(ros2 pkg prefix explore_lite)" = /work/install/explore_lite
'''


def output(*args):
    return sp.check_output(args,text=True).strip()


def flags(r,folder):
    base = H/'TAG_CH2_V634A' if r['method']=='O12' else LOCK
    mounts = [(ROOT,'/src:ro'),(base/'deploy','/validation:ro'),
              (WORK/'buildroot/install','/work/install:ro'),(LOCK/'runner/scripts/e1','/verified:ro'),
              ('/tmp/.X11-unix','/tmp/.X11-unix:rw'),(os.environ['XAUTHORITY'],'/tmp/c1_xauth:ro'),
              (folder,'/episode:rw')]
    env = ['DISPLAY=:0','XAUTHORITY=/tmp/c1_xauth','LIBGL_ALWAYS_SOFTWARE=0','QT_X11_NO_MITSHM=1',
           'NVIDIA_DRIVER_CAPABILITIES=all','ROS_DOMAIN_ID=223','ROS_LOCALHOST_ONLY=0',
           'FASTRTPS_DEFAULT_PROFILES_FILE=/src/scripts/e2/config/fastdds_udp.xml']
    return ['--pull=never','--network','bridge','--runtime','runc','--shm-size','1g',
            *[v for a,b in mounts for v in ('-v',f'{a}:{b}')],
            *[v for kv in env for v in ('-e',kv)],'-w','/src/scripts/eval49',IMAGE,'bash','-c']


def preflight(rows):
    require(os.getuid()==1000 and os.environ['DISPLAY']==':0','DESKTOP')
    require(output('docker','image','inspect','autonomous-exploration-benchmark:jazzy-harmonic',
                   '--format','{{.Id}}')==IMAGE,'IMAGE')
    require(not output('docker','ps','-q'),'BUSY')
    sp.run(['xdpyinfo'],stdout=sp.DEVNULL,check=True)
    for base in (LOCK,H/'TAG_CH2_V634A'):
        sp.run(['sha256sum','--quiet','-c','deployment.sha256','install.sha256'],cwd=base,check=True)
    sp.run(['sha256sum','--quiet','-c','external.sha256'],cwd=WORK,check=True)
    for method in {r['method']=='O12' for r in rows}:
        r = next(x for x in rows if (x['method']=='O12')==method)
        sp.run(['docker','run','--rm',*flags(r,WORK/'probe'),SETUP+PROBE],check=True)
        require(os.access(WORK/'probe/write_probe',os.W_OK),'EVIDENCE_WRITABLE')


def run(r):
    validate_request(r)
    require(not output('docker','ps','-q') and shutil.disk_usage(WORK).free>10*2**30,'RESOURCE')
    n = str(r['run_id'])
    folder = RUNS/n
    folder.mkdir()
    ep = folder/'episode'
    ep.mkdir()
    entry = reserve(n,r['episode_id'],folder,DEFAULT_REGISTRY)
    (folder/'reservation.json').write_text(json.dumps(entry))
    (ep/'request.json').write_text(json.dumps(r))
    name = 'ch2-eval-'+n
    t = time.monotonic()
    cid = output('docker','create','--name',name,*flags(r,ep),SETUP+'exec python3 -u episode.py')
    try:
        state = json.loads(output('docker','inspect',cid))[0]
        require(state['Image']==IMAGE and state['State']['Status']=='created','CONTAINER')
        (folder/'container.json').write_text(json.dumps(dict(id=cid,image=state['Image'],name=name)))
        with (folder/'container.log').open('xb') as log:
            sp.run(['docker','start','-a',cid],stdout=log,stderr=sp.STDOUT,timeout=1300,check=True)
        require(output('docker','inspect','-f','{{.State.ExitCode}}',cid)=='0','EXIT')
    finally:
        status = output('docker','inspect','-f','{{.State.Status}}',cid)
        if status=='running':
            sp.run(['docker','stop','-t','45',cid],check=True)
        sp.run(['docker','rm',cid],check=True)
        require(not output('docker','ps','-aq','--no-trunc','--filter','id='+cid),'REMOVE')
        (folder/'removed.json').write_text(json.dumps(dict(id=cid,status=status)))
    if r in (probe(),wfd_probe()):
        exits(ep,probe=True)
        if r==wfd_probe():
            check_gate(ep)
        result = dict(request=r,starts=0)
    else:
        result = audit(ep,r)
        result['shutdown_warnings'] = exits(ep)
    result.update(wall_s=time.monotonic()-t,clean=True)
    with (folder/'accepted.json').open('x') as f:
        json.dump(result,f,indent=2)
    print(result,flush=True)


def verify_not_started(folder):
    e = folder/'episode'
    require(read(e/'request.json')==plan()[2] and
            (folder/'container.log').read_text().strip().endswith('TimeoutError: PARAMETER_READ_TIMEOUT:/evaluation'),
            'WRONG_PARENT')
    require(not (e/'prestart_start_gate_audit.json').exists() and
            'START_ATTEMPT' not in (e/'timeline.jsonl').read_text() and
            not (e/'metrics/episode_boundary_events.jsonl').read_bytes().strip(),'START_UNCERTAIN')
    obs = read(e/'nav_diagnostic/observer_status.json')
    require(obs['status']=='PASS' and not obs['truncated'] and obs['flush_complete'] and
            set(obs['record_counts'])=={'odom_pose.jsonl','observer_clock_anchors.jsonl'} and
            not (e/'nav_diagnostic/navigate_status.jsonl').exists(),'ACTION_UNCERTAIN')
    reaps = [v for v in map(json.loads,(e/'timeline.jsonl').read_text().splitlines()) if v['kind']=='REAP']
    require(not read(e/'cleanup.json')['failed'] and len(reaps)==3 and
            all(v['empty'] and v['code']==0 for v in reaps) and
            read(folder/'removed.json')['id']==read(folder/'container.json')['id'],'UNCLEAN')


def check_gate(e):
    require(read(e/'request.json')==wfd_probe(),'PROBE_ID')
    params = read(e/'prestart_parameter_readback.json')
    audit_gate = read(e/'prestart_start_gate_audit.json')
    require(params['status']=='PASS' and params['episode_id']==audit_gate['episode_id']==wfd_probe()['episode_id']
            and params['parameter_results']['/evaluation'][0]['actual_value'] is True
            and audit_gate['start_attempted_monotonic_ns'] is None,'PARAMETERS')
    samples = [v for v in map(json.loads,(e/'timeline.jsonl').read_text().splitlines()) if v['kind']=='POSE_SAMPLE']
    require(len(samples)==1,'SAMPLE_COUNT')
    s = samples[0]
    require(0<s['clock_ns'] and abs(s['clock_ns']-s['tf_ns'])<10**9 and
            0<=s['map_receive_age_s']<5 and params['readback_completed_monotonic_ns']<
            s['monotonic_ns']<audit_gate['gate_completed_monotonic_ns'],'FRESHNESS')


def pending(root,rows):
    # A scene filter must not hide a previous HOLD in another block.
    done = set()
    slots = plan()
    if (root/'649003').exists():
        verify_not_started(root/'649003')
        slots[2] = wfd_recovery()
        if (root/'649013').exists():
            old = root/'649013'
            for name in ('episode/request.json','episode/timeline.jsonl','episode/cleanup.json',
                         'episode/metrics/episode_boundary_events.jsonl','episode/nav_diagnostic/observer_status.json',
                         'removed.json','container.log'):
                require((old/name).read_bytes()==(WORK/'readresume/TAG_CH2_V649/runs/649013'/name).read_bytes(),
                        'WFD_PARENT_CHANGED')
            require((root/'649010/accepted.json').is_file(),'WFD_PROBE_REQUIRED')
            exits(root/'649010/episode',probe=True)
            check_gate(root/'649010/episode')
            slots[2] = wfd_trial()
        rows = [slots[2] if r==plan()[2] else r for r in rows]
        if slots[2]==wfd_trial() and not completed(root,slots[2]):
            require(rows and rows[0]['run_id'] in (649001,649023) and slots[2] in rows,'WFD_FIRST')
    for r in slots:
        if r==plan()[0] and (root/'649001/removed.json').is_file():
            import hashlib
            manifest = WORK/'readfinal/TAG_CH2_V649.sha256'
            hashes = {p:sha for sha,p in (line.split('  ',1) for line in manifest.read_text().splitlines())}
            for name in ('request.json','timeline.jsonl','actions.json','cleanup.json','control.json'):
                path = 'runs/649001/episode/'+name
                require(hashlib.sha256((root.parent/path).read_bytes()).hexdigest()==hashes['TAG_CH2_V649/'+path],'HOLD_MUTATED')
            require(read(root/'649001/removed.json')==read(WORK/'readfinal/TAG_CH2_V649/runs/649001/removed.json'),'REMOVE')
            done.add(649001)
        elif completed(root,r):
            done.add(r['run_id'])
    return [r for r in rows if r['run_id'] not in done]


def continuation(root):
    trials = remaining_trials()
    blacklist = False
    for i,r in enumerate(trials):
        if i==2 and blacklist:
            raise ValueError('BOOKSTORE_NOT_EXHAUSTED')
        if i==0 and (root/str(r['run_id'])/'blacklist.json').is_file():
            folder = root/str(r['run_id'])
            record = audit(folder/'episode',r)
            require(record['reason']=='ALL_BLACKLISTED' and
                    record==read(folder/'blacklist.json')['metrics'],'BLACKLIST_RECORD')
            exits(folder/'episode')
            blacklist = True
            continue
        if not completed(root,r):
            require(not any((root/str(other['run_id'])).exists() for other in trials[i+1:]),'ORDER')
            return trials[i:2] if blacklist else trials[i:]
        receipt = read(root/str(r['run_id'])/'accepted.json')
        require(receipt['reason']=='EMPTY_VALID','NOT_EXHAUSTED')
    return []


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('mode',choices=['plan','preflight','probe','wfd-probe','pilot','benchmark'])
    parser.add_argument('--scene',choices=['bookstore','corridor'])
    parser.add_argument('--block')
    args = parser.parse_args()
    rows = plan(args.mode!='plan',args.scene,args.block)
    if args.mode=='plan':
        print(json.dumps(rows))
        return
    with (WORK/'batch.lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        if args.mode=='benchmark':
            require(not args.scene and not args.block,'FIXED_ORDER')
            trials = continuation(RUNS)
            if trials:
                preflight(trials)
            for r in trials:
                run(r)
                require(read(RUNS/str(r['run_id'])/'accepted.json')['reason']=='EMPTY_VALID','NOT_EXHAUSTED')
                time.sleep(20)
            return
        if args.mode=='wfd-probe':
            preflight([wfd_probe()])
            run(wfd_probe())
            return
        if args.mode=='probe':
            preflight([probe()])
            run(probe())
            return
        if args.mode=='pilot':
            receipt = read(RUNS/'649009/accepted.json')
            require(receipt['request']==probe() and receipt['starts']==0 and receipt['clean'],'NO_PROBE')
            exits(RUNS/'649009/episode',probe=True)
        remaining = pending(RUNS,rows) if args.mode=='pilot' else rows
        if not remaining:
            return
        preflight(remaining)
        if args.mode=='pilot':
            for r in remaining:
                run(r)
                time.sleep(20)


if __name__=='__main__':
    main()
