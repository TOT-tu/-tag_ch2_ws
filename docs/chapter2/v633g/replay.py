"""Run from repo root. No Docker, ROS, simulated navigation or external signals."""
from pathlib import Path
from tempfile import TemporaryDirectory
import hashlib
import json
import shutil
import sys

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT))
from scripts.e1.persistent_lifecycle_gate import evaluate_round
from scripts.e2.prepare_multistart_spawn import prepare

if not __debug__:
    raise RuntimeError("Assertions required")
home = Path.home()
benchmark = home / "autonomous-exploration-demo-benchmark"
for name in ["B2O_87029", "B1J_87030", "B2O_87031", "B1J_87032"]:
    stage = "E" if name[-2:] in ("29", "30") else "F"
    p = home / ("TAG_CH2_V633"+stage) / "runs" / name
    e = p/"episode"
    rows = list(map(json.loads, (e/"persistent_lifecycle_gate.jsonl").read_text().splitlines()))
    summary = json.loads((e/"persistent_lifecycle_gate_summary.json").read_bytes())
    assert rows and summary["mode"] == "persistent"
    for r in rows:
        assert evaluate_round(r["responses"]) == r["passed"]
    log = (e/"benchmark.log").read_text()
    control = (e/"control_session.log").read_text()
    timeout = "failed to send response to /smoother_server/change_state (timeout)" in log
    repeated = "rcl_shutdown already called" in control
    assert repeated and timeout == (name == "B1J_87032")
    print(name, "rounds", len(rows), "change_state_timeout", timeout, "double_shutdown", repeated)
    if not timeout:
        assert all(any(r["phase"]==phase and r["passed"] for r in rows)
                   for phase in ("INITIAL_WAIT", "FINAL_CONFIRMATION"))
        assert "Configuring planner_server" in log
        continue
    assert len(rows)==180 and not any(r["passed"] for r in rows)
    assert "Configuring planner_server" not in log
    assert log.index("Configuring smoother_server") < log.index("failed to send response to /smoother_server")
    names = ["/controller_server","/planner_server","/bt_navigator"]
    stable = [r for r in rows if all(r["responses"][k]["ok"] and
              r["responses"][k]["state_id"]==state for k,state in zip(names,[2,1,1]))]
    assert len(stable)==169
    print("169 complete non-active rounds, last 3 state IDs", [rows[-1]["responses"][k]["state_id"] for k in names])
    diagnostics=list(map(json.loads,(e/"runner_exit_diagnostics.jsonl").read_text().splitlines()))
    failure, = [r for r in diagnostics if r["command_category"]=="lifecycle_gate_failed"]
    print("failure labels",*(failure[k] for k in ["lifecycle_gate_mode","lifecycle_state_source","lifecycle_gate_result"]))
    assert (failure["lifecycle_gate_mode"],failure["lifecycle_state_source"],failure["lifecycle_gate_result"])==("persistent","CLI","NOT_RUN")
    spawn=json.loads(p.with_suffix(".spawn_override_manifest.json").read_bytes())
    with TemporaryDirectory() as td:
        launch=Path(td)/"launch.sh"
        shutil.copyfile(benchmark/"launch.sh",launch)
        result=prepare("S1",ROOT/"scripts/e2/config/bookstore_multistart_starts.json",launch,
            benchmark/"simulation/Week-7-8-ROS2-Navigation/bme_ros2_navigation/launch/spawn_robot.launch.py",
            benchmark/"simulation/worlds/bookstore/bookstore.world",Path(td)/"spawn.json")
        assert result["patched_launch_sha256"]==spawn["patched_launch_sha256"]==hashlib.sha256(launch.read_bytes()).hexdigest()
        print("patched launcher",result["patched_launch_sha256"])
