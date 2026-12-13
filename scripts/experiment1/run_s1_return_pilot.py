#!/usr/bin/env python3
"""Host owner of one authorized Corridor S1 V2 runtime container."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[2]
IMAGE='autonomous-exploration-benchmark:jazzy-harmonic'
IMAGE_ID='sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59'
BUILD=Path('/tmp/tag_ch2_multi_start_runtime_build_20261213')


def save(path,data):
    path.write_text(json.dumps(data,indent=2)+'\n')


def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True)
    p.add_argument('--real-execution-authorized',action='store_true');p.add_argument('--run-id',type=int,default=94001)
    args=p.parse_args();out=args.output.resolve();out.mkdir(parents=True,exist_ok=False)
    def run(cmd,name):
        r=subprocess.run(cmd,text=True,capture_output=True)
        save(out/name,dict(command=cmd,returncode=r.returncode,stdout=r.stdout,stderr=r.stderr))
        if r.returncode: raise RuntimeError(f'{name}: exit {r.returncode}')
        return r.stdout.strip()
    assert run(['docker','image','inspect','--format','{{.Id}}',IMAGE],'image_identity.json')==IMAGE_ID
    assert not run(['docker','ps','--format','{{.Names}}'],'existing_containers.json'), 'ACTIVE_CONTAINERS_REQUIRE_OWNERSHIP_REVIEW'
    display=os.environ.get('DISPLAY') or ':0'
    xauth=Path('/run/user/1000/gdm/Xauthority')
    env=os.environ.copy();env.update(DISPLAY=display,XAUTHORITY=str(xauth))
    x=subprocess.run(['xdpyinfo'],env=env,text=True,capture_output=True)
    save(out/'host_display_probe.json',dict(returncode=x.returncode,display=display,stdout=x.stdout[:1000],stderr=x.stderr))
    assert x.returncode==0,'BLOCKED_X11_ACCESS'
    mounts=['-v',f'{ROOT}:/workspace/tag_ch2_ws:rw','-v','/home/robot/frontier_exploration_ros2:/workspace/frontier_exploration_ros2:ro',
            '-v',f'{BUILD}:/tmp/tag_ch2_build:ro','-v',f'{out}:/episode:rw',
            '-v','/tmp/.X11-unix:/tmp/.X11-unix:rw','-v',f'{xauth}:/tmp/c1_xauth:ro']
    common=['--user',f'{os.getuid()}:{os.getgid()}','--network','bridge','--shm-size','1g',*mounts,
            '-e',f'DISPLAY={display}','-e','XAUTHORITY=/tmp/c1_xauth','-e','ROS_LOCALHOST_ONLY=0',
            '-e','ROS_DOMAIN_ID=231','-e','RMW_IMPLEMENTATION=rmw_fastrtps_cpp',
            '-e','LIBGL_ALWAYS_SOFTWARE=0','-e','QT_X11_NO_MITSHM=1','-e','NVIDIA_DRIVER_CAPABILITIES=all',
            '-e',f'TAG_CH2_IMAGE_ID={IMAGE_ID}','-e','TAG_CH2_RUNTIME_BUILD_ROOT=/tmp/tag_ch2_build',
            '-e','TAG_CH2_S1_V2=1','-e','TAG_CH2_CAPTURE_CONFIG=/workspace/tag_ch2_ws/scripts/experiment1/config/experiment1_s1_staged_capture_v2.json',
            '-e','GIT_CONFIG_COUNT=2','-e','GIT_CONFIG_KEY_0=safe.directory','-e','GIT_CONFIG_VALUE_0=/workspace/tag_ch2_ws',
            '-e','GIT_CONFIG_KEY_1=safe.directory','-e','GIT_CONFIG_VALUE_1=/workspace/frontier_exploration_ros2']
    files={
      'TAG_CH2_EXPLORER_BINARY_SHA':'explorer_install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_explorer',
      'TAG_CH2_CONTROL_BINARY_SHA':'explorer_install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_exploration_ctl',
      'TAG_CH2_EXPORTER_BINARY_SHA':'install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_fixed_problem_exporter',
      'TAG_CH2_EXPLORER_PARAMS_SHA':'explorer_install/frontier_exploration_ros2/share/frontier_exploration_ros2/config/params.yaml'}
    hashes={key:hashlib.sha256((BUILD/value).read_bytes()).hexdigest() for key,value in files.items()}
    for key,value in hashes.items(): common+=['-e',f'{key}={value}']
    save(out/'deployment_binary_sha256.json',hashes)
    setup='set -eo pipefail; set +u; source /opt/ros/jazzy/setup.bash; source /opt/benchmark_ws/install/setup.bash; source /tmp/tag_ch2_build/explorer_install/setup.bash; source /tmp/tag_ch2_build/install/setup.bash; export PYTHONPATH=/workspace/tag_ch2_ws/scripts/experiment1:/workspace/tag_ch2_ws/scripts/c2:/workspace/tag_ch2_ws/scripts/c3:/workspace/tag_ch2_ws/scripts/c4:/workspace/tag_ch2_ws/scripts/verification:${PYTHONPATH:-}; '
    run(['docker','run','--rm',*common,IMAGE,'bash','-lc',setup+'glxinfo -B; ros2 pkg prefix frontier_exploration_ros2; ros2 pkg prefix tag_ch2_ros_adapter; python3 -c "from rclpy.utilities import get_rmw_implementation_identifier; print(get_rmw_implementation_identifier())"'],'container_preflight.json')
    episode=f'TAG_CH2_CORRIDOR_S1_RETURN_V2_{args.run_id}'
    run(['docker','run','--rm',*common,'-e','TAG_CH2_PLAN_ONLY=1',IMAGE,'bash','-lc',setup+
         f'bash /workspace/tag_ch2_ws/scripts/experiment1/run_multi_start_runtime_recovery.sh corridor-full {args.run_id} {episode} /episode/corridor/attempt corridor'],
        'production_no_gazebo_preflight.json')
    plan=json.loads((out/'corridor/identity/plan_preflight.json').read_text())
    assert plan['identity']['status']=='PASS', 'PRODUCTION_DEPLOYMENT_PREFLIGHT_NOT_PASS'
    save(out/'runtime_environment_comparison.json',dict(image=IMAGE_ID,network='bridge',shm_bytes=1073741824,
          uid=os.getuid(),gid=os.getgid(),display=display,xauthority_read_only=True,configured_rmw='rmw_fastrtps_cpp',
          actual_rmw_source='container_preflight.json',historical_run=93007,changes=['V2 return parameter true','nonempty stage ordinal','domain 231','new run identity'],
          build_reused='Jazzy Debug; no C++ changes in current task',all_preflight_process_starts=0))
    if not args.real_execution_authorized: return 0
    episode=f'TAG_CH2_CORRIDOR_S1_RETURN_V2_{args.run_id}'
    run([sys.executable,str(ROOT/'scripts/c4/check_and_reserve_run_identity.py'),'--run-id',str(args.run_id),
         '--episode-id',episode,'--output',str(out/'host_reservation.json')],'host_run_identity_reservation.json')
    name=f'tag-ch2-corridor-s1-return-v2-{args.run_id}'
    script=setup+f'bash /workspace/tag_ch2_ws/scripts/experiment1/run_multi_start_runtime_recovery.sh corridor-full {args.run_id} {episode} /episode/corridor/attempt corridor'
    command=['docker','run','--name',name,*common,IMAGE,'bash','-lc',script]
    save(out/'runtime_command.json',dict(command=command,algorithm_head=subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True).strip(),
                                      source_hashes={str(f.relative_to(ROOT)):hashlib.sha256(f.read_bytes()).hexdigest() for f in [ROOT/'scripts/c3/run_c4_1_c1_real_capture.py',*sorted((ROOT/'scripts/experiment1').glob('*.py'))]}))
    code=None
    try:
        with (out/'runner_output.log').open('w') as stream:
            child=subprocess.Popen(command,stdout=stream,stderr=subprocess.STDOUT)
            # Independent host wall guard includes environment preparation.
            try: code=child.wait(timeout=1250)
            except subprocess.TimeoutExpired:
                subprocess.run(['docker','stop','--time','30',name],check=False)
                code=child.wait(timeout=45)
        save(out/'runner_exit.json',dict(returncode=code))
    finally:
        state=subprocess.run(['docker','inspect',name],capture_output=True,text=True)
        if state.returncode==0: save(out/'container_state.json',json.loads(state.stdout))
        removed=subprocess.run(['docker','rm',name],capture_output=True,text=True)
        absent=subprocess.run(['docker','inspect',name],capture_output=True,text=True)
        save(out/'container_cleanup.json',dict(rm_returncode=removed.returncode,post_inspect_returncode=absent.returncode,
                                             status='PASS' if removed.returncode==0 and absent.returncode!=0 else 'FAIL'))
    return code


if __name__=='__main__': raise SystemExit(main())
