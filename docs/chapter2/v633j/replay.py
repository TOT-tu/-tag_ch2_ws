"""Characterize existing cleanup behavior on temporary copies. No ROS or Docker."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

if not __debug__:
    raise RuntimeError("assertions required")
repo = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(repo), str(repo / "scripts/e1"), str(repo / "scripts/e2")]
from test_runner_exit_diagnostics import WRITER, REAL_CLEANUP
from monitor_e1_runtime import run_monitor
from capture_e2_runner import _critical_evidence_index
from finalize_episode_metrics import finalize_episode

wrapper = (repo / "scripts/e2/run_ch2_formal_bookstore.sh").read_text()
outer_check = wrapper.split("<<'PYREADINESS'\n", 1)[1].split("\nPYREADINESS", 1)[0]
load = lambda path: json.loads(path.read_bytes())
oracle = "oracle_cleanup_status.json"
closure = "decision_navigation_closure_summary.json"
base = Path.home() / "TAG_CH2_V633"
idle = load(Path(str(base)+"I")/"runs/B1J_87034/episode"/oracle)
assert idle["status"] == "ORACLE_IDLE_CONFIRMED" and idle["active_decision"] is False
busy = dict(idle, status="ORACLE_CLEANUP_UNCONFIRMED", active_decision=True)
conflict = dict(idle, active_decision=True)

# External process operations are stubbed. Never target a saved PID. Use the
# existing shell trap verbatim, including summary, readiness and index writers.
shell = r'''
set -eu
OUTPUT_DIRECTORY=$1
RUN_ID=$2
START_REQUEST_STATE=$3
READINESS_ONLY=$4
SKIP_TAG_CH2=$5
SCENE=bookstore
RUNNER_DIAGNOSTICS="$1/runner_exit_diagnostics.jsonl"
RUNNER_CLEANUP_ENTERED=false
RUNNER_CLEANUP_TRIGGER=NONE
RUNNER_STAGE=OFFLINE_REPLAY
ENABLE_NAV_STALL_OBSERVER=true
CONTROL_STOP_RESULT=NOT_RUN
CONTROL_SESSION_PID=""
CONTROL_SOCKET=offline
PERSISTENT_PROBE_PID=""
control_request() {
  [[ "$1" == STOP ]] && cat ../stop-input
}
timeout() {
  [[ "$4" == terminate-identity ]] || return 90
  basename "$5" >> ../calls
  if [[ "$5" == */tag_ch2_process_identity.json && -f ../late ]]; then
    grep '^oracle_cleanup=' process_cleanup_summary.txt > ../prior
    cp ../late oracle_cleanup_status.json
  fi
  return 0
}
''' + WRITER + '\n' + REAL_CLEANUP + '\ntrap cleanup EXIT\nexit 0\n'


def put(path, value):
    if value is None:
        path.unlink(missing_ok=True)
    else:
        path.write_text(value if isinstance(value, str) else json.dumps(value))


def probe(name, case, before, expect, verdict, *, late=None, change=None):
    mode = {"87034": "I", "87033": "I", "87031": "F", "87021": ""}[name[-5:]]
    source = Path(str(base)+mode) / "runs" / name / "episode"
    with tempfile.TemporaryDirectory() as tmp:
        top = Path(tmp)
        d = top / "copy/episode"
        shutil.copytree(source, d)
        req = load(d / "episode_request.json")
        ready = req["status"] == "READINESS_ONLY"
        native = req["algorithm_id"] == "ORIGINAL_MRTSP"
        state = "NOT_SENT" if ready else "SENT_CONFIRMED"
        assert (f"start_request_state={state}\n" in (d / "process_cleanup_summary.txt").read_text())
        if not ready:
            stop = load(d/"cleanup_stop.log")
            assert stop["ok"] and stop["idle"]["confirmed"] and stop["response"]["accepted"]
            shutil.copyfile(d/"cleanup_stop.log", top/"copy/stop-input")
        for f in ("process_cleanup_summary.txt", "critical_evidence_index.json", "readiness_only_result.json",
                  "cleanup_stop.log", "metrics/episode_metric_admission.json"):
            (d/f).unlink(missing_ok=True)
        put(d / oracle, before)
        put(top/"copy/late", late)
        if change == "absent":
            (d/closure).unlink(missing_ok=True)
        elif change == "negative":
            # Generate closure from altered upstream evidence, never inject
            # the decision list used by E1 to choose its fallback.
            decision = d / "decision_1.json"
            data = load(decision)
            assert data["query_cleanup_confirmed"] is True
            data["query_cleanup_confirmed"] = False
            put(decision, data)
            (d/closure).unlink()
            trigger = run_monitor(evidence_root=d, duration_s=3, pid=os.getpid(),
                                  output=d/closure, run_id=req["episode_id"], mode="EXPERIMENT_MODE")
            assert trigger["episode_complete"] and trigger["reason"] == "FRONTIER_EXHAUSTED"
            rows = load(d/closure)["decisions"]
            assert len(rows) == 13 and [r["decision_id"] for r in rows
                                       if r["query_cleanup_confirmed"] is False] == [1]
        elif change == "empty":
            c = load(d/closure)
            assert len(c["decisions"]) == 13
            c["decisions"] = []
            put(d/closure, c)
        elif change == "early_rviz":
            p = d/"benchmark.log"
            rows = p.read_text().splitlines()
            i = next(i for i, s in enumerate(rows) if "rviz2-1]: process has died" in s)
            rows.insert(next(i for i, s in enumerate(rows) if "signal_handler(" in s), rows.pop(i))
            p.write_text("\n".join(rows)+"\n")
        rc = subprocess.run(["bash", "-c", shell, str(repo/"scripts/e1/run_e1_online.sh"),
                             d, req["episode_id"], state, str(ready).lower(), str(native).lower()],
                            cwd=d, env={"PATH": os.environ["PATH"], "PYTHONDONTWRITEBYTECODE":"1"},
                            capture_output=True, text=True, timeout=12)
        assert rc.returncode == 0, (case, rc.stderr)
        calls = (d.parent / "calls").read_text().splitlines()
        assert len(calls) == len(set(calls)) == (6 if native else 8)
        summary = (d / "process_cleanup_summary.txt").read_text()
        if late is not None:
            assert load(d / oracle) == late
            assert (d.parent / "prior").read_text().strip() == "oracle_cleanup=" + expect
        fields = dict(s.split("=",1) for s in summary.splitlines() if "=" in s)
        assert fields.get("oracle_cleanup", "NO_FIELD") == expect, (case, summary)
        assert fields["nav_stall_observer_flush"] == "CONFIRMED"
        if expect == "NO_FIELD":
            assert "JSONDecodeError" in summary
        if ready:
            captured = _critical_evidence_index(d.parent, name[-5:])
            put(d.parent/"critical_evidence_index.json", captured)
            out = top/"readiness_final.json"
            # Replay the wrapper's actual Python block with recorded container results.
            result = load(source.parent.with_suffix(".readiness_final.json"))
            exits = [str(result[k]) for k in ("outer_exit_code","container_remove_exit_code","container_absent_exit_code")]
            values = dict(item.split("=",1) for item in source.parent.with_suffix(".cleanup.txt").read_text().split())
            outer = subprocess.run([sys.executable, "-B", "-c", outer_check, d/"readiness_only_result.json",
                                    *exits, values["absent_verified"], out, values["inspect_exit"]],
                                   capture_output=True, text=True)
            assert outer.returncode == 0, outer.stderr
            check = load(out)
            actual = check["status"]
            assert check["process_cleanup_summary"].get("oracle_cleanup") == expect
            assert all(check["outer_cleanup_checks"].values()) and check["explorer_start_sent"] is False
            reasons = []
        else:
            result = finalize_episode(d, d/"metrics/episode_metric_admission.json")
            actual = result["metric_admission_status"]
            reasons = result["rejection_reasons"]
            if verdict == "NOT_ADMITTED":
                assert reasons == ["CLEANUP_NOT_CONFIRMED"], (case, reasons)
                assert "oracle_cleanup" in result["cleanup_validation"]["parsed"]["missing_or_invalid_fields"]
            else:
                assert not reasons and result["return_identity_crosscheck"]["status"] == "PASS", (case, reasons)
        print(name, case, expect, actual, reasons, flush=True)
        assert actual == verdict, (case, verdict, actual)


if __name__ == "__main__":
    print("SYNTHETIC_TEST on historical copies. Observed behavior, not acceptance criteria.")
    print("source input summary_oracle outer_readiness_or_metric reasons")
    probe("B2O_87033", "original", None, "NOT_APPLICABLE", "READY_NO_START")
    for case, value, late in (("idle_before",idle,None), ("idle_late",None,idle),
                              ("busy",busy,None), ("missing",None,None)):
        probe("B1J_87034", case, value, "NOT_VERIFIED", "READY_NO_START", late=late)
    probe("B2O_87031", "original", None, "NOT_APPLICABLE", "PASS")
    probe("B2O_87031", "rviz_death_line_before_signal", None, "NOT_APPLICABLE", "PASS", change="early_rviz")
    for case, value, expect, verdict, late, change in (
        ("idle", idle, "CONFIRMED", "PASS", None, None),
        ("busy", busy, "UNCONFIRMED", "NOT_ADMITTED", None, None),
        ("malformed", "{", "NO_FIELD", "NOT_ADMITTED", None, None),
        ("missing_both", None, "NOT_VERIFIED", "NOT_ADMITTED", None, "absent"),
        ("idle_without_closure", idle, "NOT_VERIFIED", "NOT_ADMITTED", None, "absent"),
        ("missing_empty_closure", None, "UNCONFIRMED", "NOT_ADMITTED", None, "empty"),
        ("missing_one_negative", None, "UNCONFIRMED", "NOT_ADMITTED", None, "negative"),
        ("missing_all_13_positive", None, "CONFIRMED", "PASS", None, None),
        ("idle_active_true", conflict, "CONFIRMED", "PASS", None, None),
        ("idle_one_negative", idle, "CONFIRMED", "PASS", None, "negative"),
        ("idle_then_busy", idle, "CONFIRMED", "PASS", busy, None),
        ("busy_then_idle", busy, "UNCONFIRMED", "NOT_ADMITTED", idle, None),
    ):
        probe("B1J_87021", case, value, expect, verdict, late=late, change=change)
