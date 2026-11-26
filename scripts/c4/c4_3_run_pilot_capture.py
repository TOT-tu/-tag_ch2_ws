#!/usr/bin/env python3
"""Run the nine-slot C4-3-A pilot capture and freeze one selection directory."""
from __future__ import annotations
import argparse, csv, hashlib, json, os, shutil, subprocess, time, uuid
from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[2]
sys.path[:0]=[str(ROOT/"scripts/c2"),str(ROOT/"scripts/c3"),str(ROOT/"scripts/c4")]
import c4_3_pilot_capture as capture
import c4_3_selection_protocol as selection
from c4_3_validate_pilot_freeze import validate as validate_pilot_freeze
from c4_3_configuration import validate_deployment

IMAGE="autonomous-exploration-benchmark:jazzy-harmonic"
IMAGE_ID="sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59"
FRONTIER_SHA="37db975e0ec26cba504a194b0d5dad2a22d6d012"

def sha(path): return hashlib.sha256(Path(path).read_bytes()).hexdigest()
def save(path,value):
    Path(path).parent.mkdir(parents=True,exist_ok=True)
    Path(path).write_text(json.dumps(value,indent=2,sort_keys=True,allow_nan=False)+"\n")
def require(v,m):
    if not v: raise RuntimeError(m)

def classify_exporter_exit(summary_path):
    """Classify an exited exporter from its production summary, never by exit code alone."""
    try:
        summary=json.loads(Path(summary_path).read_text())
    except (OSError, json.JSONDecodeError):
        return "UNEXPECTED_EXPORTER_EXIT"
    reason=summary.get("terminal_reason")
    return reason if reason in {"CAPTURE_DEADLINE_REACHED","EXPORT_LIMIT_REACHED","REQUESTED_STOP","EXPORTER_INTERNAL_ERROR"} else "UNEXPECTED_EXPORTER_EXIT"

def episode_id(slot): return f"c4-3-c2-a-{slot.lower()}-{uuid.uuid4().hex}"

def run_episode(*, slot, registration, run_root, deployment, algorithm_repo, frontier_repo,
                explorer_params, validator, algorithm_sha, launcher):
    slot_root=Path(run_root)/slot
    attempt=slot_root/"attempt"; output=slot_root/"slot_result.json"
    slot_root.mkdir(parents=True,exist_ok=False)
    slot_root.chmod(0o777)
    save(slot_root/"episode_registration.json",registration)
    explorer=str(Path(deployment)/"deployment_ws/install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_explorer")
    control=str(Path(deployment)/"deployment_ws/install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_exploration_ctl")
    exporter=str(Path(deployment)/"deployment_ws/install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_fixed_problem_exporter")
    for p in (explorer,control,exporter,validator,explorer_params): require(Path(p).is_file(),"DEPLOYMENT_FILE_MISSING:"+str(p))
    container=f"tag_ch2_c4_3_{slot.lower()}_{os.getpid()}_{int(time.time())}"
    command=["docker","create","--name",container,"--network","bridge","--shm-size","1g",
             "-e","ROS_DISTRO=jazzy","-e",f"ROS_DOMAIN_ID={190+int(slot[-2:])}","-e","ROS_LOCALHOST_ONLY=1","-e","DISPLAY=:0","-e","QT_X11_NO_MITSHM=1","-e","XAUTHORITY=/tmp/c1_xauth","-e","NVIDIA_DRIVER_CAPABILITIES=all","-e","LIBGL_ALWAYS_SOFTWARE=0",
             "-e",f"TAG_CH2_IMAGE_ID={IMAGE_ID}","-e",f"TAG_CH2_EXPLORER_BINARY_SHA={sha(explorer)}",
             "-e",f"TAG_CH2_CONTROL_BINARY_SHA={sha(control)}","-e",f"TAG_CH2_EXPORTER_BINARY_SHA={sha(exporter)}",
             "-e",f"GIT_CONFIG_COUNT=2","-e","GIT_CONFIG_KEY_0=safe.directory","-e","GIT_CONFIG_VALUE_0=/workspace/tag_ch2_ws",
             "-e","GIT_CONFIG_KEY_1=safe.directory","-e","GIT_CONFIG_VALUE_1=/workspace/frontier_exploration_ros2",
             "-v",f"{algorithm_repo}:/workspace/tag_ch2_ws:ro","-v",f"{frontier_repo}:/workspace/frontier_exploration_ros2:ro",
             "-v",f"{deployment}:/evidence:ro","-v",f"{slot_root}:{slot_root}","-v","/tmp/.X11-unix:/tmp/.X11-unix:rw","-v","/run/user/1000/gdm/Xauthority:/tmp/c1_xauth:ro",
             IMAGE,"bash","-lc",
             "set -eo pipefail; set +u; source /opt/ros/jazzy/setup.bash; source /evidence/deployment_ws/install/setup.bash; set -u; "
             "export PYTHONPATH=/workspace/tag_ch2_ws/scripts/c2:/workspace/tag_ch2_ws/scripts/c3:/workspace/tag_ch2_ws/scripts/c4:$PYTHONPATH; "
             'exec python3 /workspace/tag_ch2_ws/scripts/c4/c4_3_pilot_capture.py "$@"', "bash",
             "--protocol","/workspace/tag_ch2_ws/TAG_CH2_C4_3_SELECTION_PROTOCOL_V2.json",
             "--configuration","/workspace/tag_ch2_ws/TAG_CH2_C4_3_PILOT_CAPTURE_CONFIGURATION_V3.json",
             "--output",str(output),"--real","--real-execution-authorized",
             "--slot",slot,"--episode-id",registration["episode_id"],"--attempt-root",str(attempt),
             "--runner-command","python3","/workspace/tag_ch2_ws/scripts/c3/run_c4_1_c1_real_capture.py",
             "--run-id",str(3000+int(slot[-2:])),"--expected-explorer-revision",FRONTIER_SHA,
             "--explorer-executable","/evidence/deployment_ws/install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_explorer",
             "--control-executable","/evidence/deployment_ws/install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_exploration_ctl",
             "--explorer-params-file","/workspace/frontier_exploration_ros2/config/params.yaml",
             "--validator","/workspace/tag_ch2_ws/scripts/verification/validate_c1_problem.py",
             "--benchmark-launch-script","/opt/benchmark_ws/launch.sh","--max-candidates","12",
             "--capture-configuration","/workspace/tag_ch2_ws/TAG_CH2_C4_3_PILOT_CAPTURE_CONFIGURATION_V3.json"]
    subprocess.run(command,check=True,stdout=(slot_root/"container_create.txt").open("w"))
    try:
        with (slot_root/"container_id.txt").open("w") as out: out.write(container+"\n")
        completed=subprocess.run(["docker","start","-a",container],stdout=(slot_root/"container_output.log").open("w"),stderr=subprocess.STDOUT,check=False)
        exit_code=completed.returncode
        save(slot_root/"container_state.json",json.loads(subprocess.check_output(["docker","inspect",container])))
    finally:
        subprocess.run(["docker", "exec", container, "chmod", "-R", "a+rwX", str(slot_root)],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
        subprocess.run(["docker","rm","-f",container],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,check=False)
    removed=subprocess.run(["docker","inspect",container],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode!=0
    summary=slot_root/"attempt/runtime/real_execution_summary.json"
    if summary.is_file():
        actual=json.loads(summary.read_text())
    else: actual={"status":"SAFETY_BLOCKED","error":"REAL_EXECUTION_SUMMARY_MISSING"}
    records=capture.records_from_capture(registration,attempt,attempt/"capture_metadata") if attempt.is_dir() else []
    result={"pilot_slot_id":slot,"episode_id":registration["episode_id"],"run_id":3000+int(slot[-2:]),"container_exit_code":exit_code,"container_removed":removed,"actual_status":actual.get("status"),"records":records,"summary":actual,"formal_start_count":int(actual.get("start_requested",False))}
    save(output,result)
    return result

def orchestrate_slots(protocol, config, run_root, executor, *, continue_after_safety_failure=False):
    """Run the production slot state machine with an injectable episode executor."""
    if continue_after_safety_failure:
        raise ValueError("FORMAL_CONTINUE_AFTER_SAFETY_FAILURE_FORBIDDEN")
    run_root = Path(run_root)
    run_root.mkdir(parents=True, exist_ok=True)
    all_records, attempts, results = [], [], []
    blocked = False
    for planned in protocol["identity_payload"]["episode_plan"]:
        slot = planned["pilot_slot_id"]
        if blocked:
            attempts.append({"pilot_slot_id": slot, "target_candidate_count": planned["target_candidate_count"],
                             "status": "NOT_RUN", "reason": "PRIOR_SAFETY_BLOCK"})
            continue
        registration = capture.register_episode(protocol, config, slot, episode_id(slot))
        result = executor(slot, registration, run_root / slot)
        status = result.get("actual_status", result.get("status"))
        if status not in {"CAPTURE_COMPLETED_WITH_ELIGIBLE_PROBLEM", "NO_ELIGIBLE_CAPTURE",
                          "PRE_START_GATE_BLOCKED", "SAFETY_GATE_BLOCKED", "SAFETY_BLOCKED", "CAPTURE_ABORTED"}:
            raise ValueError("CAPTURE_STATUS_INVALID:" + str(status))
        result.setdefault("pilot_slot_id", slot)
        result.setdefault("episode_id", registration["episode_id"])
        results.append(result)
        if status not in {"SAFETY_GATE_BLOCKED", "PRE_START_GATE_BLOCKED", "SAFETY_BLOCKED", "CAPTURE_ABORTED"}:
            all_records.extend(result.get("records", []))
        attempts.append({"pilot_slot_id": slot, "target_candidate_count": planned["target_candidate_count"],
                         "episode_id": registration["episode_id"], "status": status,
                         "records": result.get("records", [])})
        if status in {"SAFETY_GATE_BLOCKED", "PRE_START_GATE_BLOCKED", "SAFETY_BLOCKED", "CAPTURE_ABORTED"} \
                and not continue_after_safety_failure:
            blocked = True
    validated = capture.build_records(protocol, all_records)
    freeze_dir = run_root / "selection"
    capture.freeze_records(validated, protocol, config, freeze_dir, attempts,
                           evidence_type="REAL_ROS_EVIDENCE")
    return {"results": results, "attempts": attempts, "records": validated,
            "freeze_dir": freeze_dir, "blocked": blocked}

def main():
    ap=argparse.ArgumentParser();ap.add_argument("--output",type=Path,required=True);ap.add_argument("--deployment",type=Path,required=True);ap.add_argument("--algorithm-repo",type=Path,default=ROOT);ap.add_argument("--frontier-repo",type=Path,default=Path("/home/robot/frontier_exploration_ros2"));ap.add_argument("--algorithm-sha",required=True);ap.add_argument("--validator",type=Path,default=ROOT/"scripts/verification/validate_c1_problem.py");ap.add_argument("--explorer-params",type=Path,default=Path("/home/robot/frontier_exploration_ros2/config/params.yaml"));ap.add_argument("--continue-after-safety-failure",action="store_true");a=ap.parse_args()
    protocol=selection.validate_protocol(ROOT/"TAG_CH2_C4_3_SELECTION_PROTOCOL_V2.json");config=capture.load_config(ROOT/"TAG_CH2_C4_3_PILOT_CAPTURE_CONFIGURATION_V3.json",ROOT/"TAG_CH2_C4_3_SELECTION_PROTOCOL_V2.json")
    actual_algorithm_sha=subprocess.check_output(["git","-C",str(a.algorithm_repo),"rev-parse","HEAD"],text=True).strip()
    require(a.algorithm_sha==actual_algorithm_sha,"SOURCE_SHA_MISMATCH:"+actual_algorithm_sha)
    actual_image=subprocess.check_output(["docker","image","inspect",IMAGE,"--format","{{.Id}}"],text=True).strip();require(actual_image==IMAGE_ID,"IMAGE_ID_MISMATCH")
    require(a.frontier_repo.joinpath(".git").exists(),"FRONTIER_REPO_MISSING")
    run_root=a.output;run_root.mkdir(parents=True,exist_ok=False)
    save(run_root/"pilot_run_manifest.json",{"schema":"tag_ch2_c4_3_c2_a_pilot_run_manifest_v2","status":"IN_PROGRESS","selection_protocol_id":protocol["selection_protocol_id"],"capture_configuration_id":config["capture_configuration_id"],"algorithm_sha":a.algorithm_sha,"frontier_sha":FRONTIER_SHA,"image_id":actual_image,"slots":[x["pilot_slot_id"] for x in protocol["identity_payload"]["episode_plan"]]})
    def execute(slot, registration, slot_root):
        try:
            return run_episode(slot=slot, registration=registration, run_root=run_root,
                deployment=a.deployment, algorithm_repo=a.algorithm_repo, frontier_repo=a.frontier_repo,
                explorer_params=a.explorer_params, validator=a.validator, algorithm_sha=a.algorithm_sha, launcher=None)
        except Exception as error:
            result={"pilot_slot_id":slot,"episode_id":registration["episode_id"],"actual_status":"SAFETY_BLOCKED",
                    "error":f"{type(error).__name__}: {error}","records":[]}
            save(Path(slot_root)/"slot_result.json", result)
            return result
    state=orchestrate_slots(protocol, config, run_root, execute,
                            continue_after_safety_failure=a.continue_after_safety_failure)
    attempts=state["attempts"]; results=state["results"]; validated=state["records"]; freeze_dir=state["freeze_dir"]
    independent = validate_pilot_freeze(
        freeze_dir, ROOT/"TAG_CH2_C4_3_SELECTION_PROTOCOL_V2.json",
        ROOT/"TAG_CH2_C4_3_PILOT_CAPTURE_CONFIGURATION_V3.json")
    save(run_root/"selection_independent_validation.json",{"status":independent["status"],"records":validated,**independent})
    save(run_root/"capture_attempts.json",{"schema":"tag_ch2_c4_capture_attempts_v1","evidence_type":"REAL_ROS_EVIDENCE","attempts":attempts})
    selected_count=sum(x.get("selection_status")=="SELECTED_PRE_QUERY" for x in validated)
    final_status="COMPLETED" if len(attempts)==9 and not state["blocked"] else "PARTIALLY_COMPLETED"
    save(run_root/"pilot_run_manifest.json",{"schema":"tag_ch2_c4_3_c2_a_pilot_run_manifest_v2","status":final_status,"selection_protocol_id":protocol["selection_protocol_id"],"capture_configuration_id":config["capture_configuration_id"],"algorithm_sha":a.algorithm_sha,"frontier_sha":FRONTIER_SHA,"image_id":actual_image,"slots":[x["pilot_slot_id"] for x in protocol["identity_payload"]["episode_plan"]]})
    save(run_root/"pilot_slot_summary.json",{"status":final_status,"slot_count":len(attempts),"results":results,"selected_count":selected_count})
    print(json.dumps({"status":final_status,"output":str(run_root),"selected_count":selected_count},sort_keys=True));return 0
if __name__=="__main__":
    try: raise SystemExit(main())
    except Exception as e: print(json.dumps({"status":"FAIL","error":f"{type(e).__name__}: {e}"}),file=sys.stderr);raise SystemExit(1)
