"""Run in the local evidence root after completing the six no-Start gates."""
import csv, json, hashlib, re, subprocess, sys
from pathlib import Path
from datetime import datetime

def read(p):
    return json.loads(p.read_bytes())

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def run(*args):
    return subprocess.check_output(args,text=True).strip()

def stamp(text):
    return datetime.fromisoformat(re.sub(r"([.][0-9]{6})[0-9]+",r"\1",text))

if not __debug__:
    raise RuntimeError("Run with assertions enabled")
scripts=Path(__file__).resolve().parent

seen=set()
prev=None
out=csv.writer(sys.stdout,delimiter='\t',lineterminator='\n')
out.writerow('alias id seed plan_key scene status pose_mm yaw_rad stable_s scan_valid global_raw_valid scan_gap_m lethal_center_gap_m scan_forward_gap_m lethal_forward_gap_m inside_peak elapsed_s after_confirm_s shutdown_exits control_shutdown_error'.split())
for alias in 'B0 B1 B2 C0 C1 C2'.split():
    p,=[d for d in Path('runs').glob(alias+'J_*') if d.is_dir()]
    e=p/'episode'
    def outer(k): return read(p.with_suffix('.'+k+'.json'))
    def inner(k): return read(e/(k+'.json'))
    ident=outer('identity_manifest')
    rid=str(ident['run_id'])
    assert ident['start_alias']==alias and p.name==alias+'J_'+rid
    assert ident['plan_key'] not in seen
    seen.add(ident['plan_key'])
    assert outer('identity')['entry']['plan_key']==ident['plan_key']
    assert outer('spawn_override_manifest')['configuration_sha256']==ident['start_config_sha256']
    assert outer('attach')['client_exit']==0 and outer('attach')['reason']=='RETURNED'
    assert not p.with_suffix('.blocked').exists()
    state,=outer('container_state')
    assert state['State']['ExitCode']==0 and not state['State']['Running']
    assert outer('attach')['container_id']==state['Id']
    gap='NA'
    if prev:
        gap=round((stamp(state['Created'].replace('Z','+00:00'))-prev).total_seconds(),3)
        assert gap>=20
    prev=stamp(Path(p.name+'.confirmed').read_text().strip().replace(',','.'))
    req=inner('episode_request')
    assert req['real_ros_start_count']==req['real_action_submission_count']==0
    assert not (e/'explorer_start.log').exists()
    assert inner('control_service_identity')['count']==1
    assert inner('nav_diagnostic/observer_shutdown')['flush_complete']
    gate=inner("persistent_lifecycle_gate_summary")
    assert gate["rounds"][-1]["passed"] and gate["rounds"][-1]["phase"]=="FINAL_CONFIRMATION"
    assert gate["run_id"]==ident["episode_id"]
    for suffix in ("","_stable"):
        ready=inner("environment_readiness"+suffix)
        assert set(ready["samples"])=={"scan","occupancy","global_costmap","global_raw","local_costmap"}
        assert set(ready["transforms"])=={"map_to_base","map_to_odom","odom_to_base"}
        assert set(ready["lifecycle_states"])=={"planner_server","controller_server","bt_navigator","slam_toolbox"}
    pose=inner('gazebo_initial_entity_pose')
    for k in ['world_sha256','start_config_sha256','start_pose_sha256','episode_id','start_alias']:
        assert pose[k]==ident[k]
    for side in ['first','second']:
        assert pose['raw_'+side+'_sha256']==digest(e/('gazebo_initial_entity_pose.json.raw_'+side+'.jsonstream'))
    final=outer("readiness_final")
    assert final["status"]=="READY_NO_START" and final["explorer_start_sent"] is False
    assert all(final["checks"].values()) and all(final["outer_cleanup_checks"].values())
    assert "cold idle" in (e/"frontier_explorer.log").read_text()
    for root in p,e:
        files=read(root/"critical_evidence_index.json")["files"]
        assert files
        for key,meta in files.items():
            if meta.get("sha256"):
                assert digest(root/key)==meta["sha256"],key
    run('python3',str(scripts/'gate.py'),rid,p.name)
    run('bash',str(scripts/'checkmaps'),p.name)
    nearby=json.loads(run('python3',str(scripts/'nearby.py'),p.name))
    a,b=nearby['/scan'],nearby['/local_costmap/costmap']
    s=inner('environment_readiness_stable')
    log=(e/'benchmark.log').read_text(errors='replace')
    errors=[]
    for m in re.finditer(r'\[ERROR\] \[([^]]+)\]: process has died .*?exit code (-?\d+)',log):
        assert '['+m[1]+']' in log[:m.start()]
        errors.append(m[1]+'='+m[2])
    rc='rcl_shutdown already called' in (e/'control_session.log').read_text()
    def fmt(v):return 'NA' if v is None else round(v,4)
    out.writerow([alias,rid,ident['seed'],ident['plan_key'],ident['scene_id'],outer('readiness_final')['status'],
        fmt(1000*pose['position_error_m']),pose['yaw_error_rad'],fmt((s['checked_ns']-inner('environment_readiness')['checked_ns'])/1e9),
        s['samples']['scan']['valid'],s['samples']['global_raw']['valid'],fmt(a['nearest_padded']),fmt(b['nearest_padded']),
        fmt(a['forward_gap']),fmt(b['forward_gap']),nearby['peak_inside'],fmt(outer('attach')['elapsed_s']),gap,','.join(errors) or 'none',rc])
assert len(seen)==6
