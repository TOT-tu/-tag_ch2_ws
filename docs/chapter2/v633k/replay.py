"""V6.33K verify cleanup and metric rejection on temporary copies. No ROS or Docker."""
import json
import os
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

if not __debug__:
    raise RuntimeError("assertions required")
repo = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(repo), str(repo / "scripts/e1"), str(repo / "scripts/e2")]
from monitor_e1_runtime import run_monitor
from capture_e2_runner import _critical_evidence_index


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
source() { [[ "$1" == /opt/ros/jazzy/setup.bash ]] || builtin source "$@"; }
git() { if [[ "$*" == *rev-parse* ]]; then printf '%040d\n' 1; fi; }
setsid() { return 0; }
rm() {
  if [[ "$2" == /tmp/tag_ch2_e1_control_* ]]; then return 0; fi
  [[ "$2" == "$OUTPUT_DIRECTORY/.observer_process_cleanup" ]] && command rm "$@"
}
python3() {
  if [[ "$1" == */runtime_guards.py && "$2" == validate-manifest ]]; then return 0; fi
  if [[ "$1" == */runtime_guards.py && "$2" == capture-pid ]]; then
    # Enter the real EXIT trap with historical session inputs. No service calls.
    START_REQUEST_STATE=$HISTORY
    CONTROL_SOCKET=offline
    ENABLE_NAV_STALL_OBSERVER=true
    if [[ "$HISTORY" == SENT_CONFIRMED ]]; then READINESS_ONLY=false; fi
    control_request() { [[ "$1" == STOP ]] && cat ../stop-input; }
    exit 0
  fi
  command python3 "$@"
}
timeout() {
  [[ "$4" == terminate-identity ]] || return 90
  basename "$5" >> ../calls
  if [[ "$5" == */tag_ch2_process_identity.json && -f ../late ]]; then
    grep '^oracle_cleanup=' process_cleanup_summary.txt > ../prior || true
    cp ../late oracle_cleanup_status.json
  fi
  return 0
}
'''


def put(path, value):
    if value is None:
        path.unlink(missing_ok=True)
    else:
        path.write_text(value if isinstance(value, str) else json.dumps(value))


def probe(name, case, before, reason, *, late=None, change=None, after=None):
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
        (top/".git").mkdir()
        (top/"fixture").write_text(shell)
        args = ["bash", repo/"scripts/e1/run_e1_online.sh", "--readiness-only", "--bookstore",
                "--source-revision", "1".zfill(40), "--deployment-manifest", "fixture",
                "--params-file", "fixture", "--output", d, "--algorithm-id", req["algorithm_id"]]
        if native:
            args.append("--skip-tag-ch2")
        rc = subprocess.run(args, cwd=d, env={"PATH": os.environ["PATH"], "PYTHONDONTWRITEBYTECODE":"1",
                            "BASH_ENV": str(top/"fixture"), "TAG_CH2_SOURCE_CHECKOUT": str(top),
                            "TAG_CH2_ALGORITHM_CHECKOUT": str(top), "HISTORY": state},
                            capture_output=True, text=True, timeout=12)
        ok = reason == "OK"
        assert rc.returncode == (0 if ok else 1), (case, rc.stderr)
        summary = (d/"process_cleanup_summary.txt").read_text()
        expected = "NOT_APPLICABLE" if native else "CONFIRMED" if ok else "UNCONFIRMED"
        assert "oracle_cleanup="+expected in summary and "Traceback" not in summary, (case, summary)
        if not native:
            assert "oracle_reason="+reason+"\n" in summary, (case, summary)
            assert "cleanup_tag_ch2_launch=CONFIRMED" in summary
        if late is not None:
            assert load(d/oracle) == late and not (d.parent/"prior").read_text()
        index = load(d/"critical_evidence_index.json")["files"]
        for f in ("process_cleanup_summary.txt", oracle):
            if (d/f).exists():
                assert index[f]["sha256"] == hashlib.sha256((d/f).read_bytes()).hexdigest()
        if ready:
            put(d.parent/"critical_evidence_index.json", _critical_evidence_index(d.parent, name[-5:]))
            out = top/"readiness_final.json"
            values = dict(item.split("=",1) for item in source.parent.with_suffix(".cleanup.txt").read_text().split())
            outer = subprocess.run([sys.executable, "-B", "-c", outer_check, d/"readiness_only_result.json",
                                    str(rc.returncode), values["remove_exit"], values["absent_exit"],
                                    values["absent_verified"], out, values["inspect_exit"]])
            check = load(out)
            assert outer.returncode == rc.returncode and check["explorer_start_sent"] is False
            assert check["status"] == ("READY_NO_START" if ok else "FAILED")
            assert check["outer_cleanup_checks"]["e1_cleanup"] == ok
            assert check["outer_cleanup_checks"]["capture_index"] and check["outer_cleanup_checks"]["e1_index"]
            print(case, reason, check["status"])
        else:
            put(d/"runner_invocation_status.json", {"runner_exit_code": rc.returncode})
            if after == "FINAL_NOT_IDLE":
                put(d/oracle, busy)
            elif after == "FINAL_MISSING":
                (d/oracle).unlink()
            elif after == "DECISION_UNCONFIRMED":
                f = d/"decision_1.json"
                put(f, dict(load(f), query_cleanup_confirmed=False))
            elif after == "RUN_MISMATCH":
                c = load(d/closure)
                c["episode_completion"]["expected_run_id"] = "other"
                put(d/closure, c)
            elif after == "DECISION_SET_MISMATCH":
                c = load(d/closure)
                c["decisions"].pop()
                put(d/closure, c)
            elif after == "SUMMARY_MISMATCH":
                (d/"process_cleanup_summary.txt").write_text(summary.replace("oracle_reason=OK","oracle_reason=BAD"))
            out = top/"metric.json"
            cli = subprocess.run([sys.executable, "-B", repo/"scripts/e2/finalize_episode_metrics.py",
                                  "--episode-root", d, "--output", out], capture_output=True, text=True)
            result = load(out)
            reasons = set(result["rejection_reasons"])
            expected = set()
            if not ok or after:
                expected = {"CLEANUP_NOT_CONFIRMED", "ORACLE_"+(after or reason)}
                if not ok:
                    expected.add("RUNNER_NONZERO_EXIT")
            assert reasons == expected, (case, reasons, expected)
            assert cli.returncode == (2 if reasons else 0)
            assert result["metric_admission_status"] == ("NOT_ADMITTED" if reasons else "PASS")
            print(case, reason, result["metric_admission_status"], sorted(reasons))


if __name__ == "__main__":
    probe("B2O_87033", "O_ready", None, "OK")
    probe("B2O_87031", "O_started", None, "OK")
    for case, value, late, reason in [
        ("early_idle", idle, None, "OK"), ("late_idle", None, idle, "OK"),
        ("missing", None, None, "FINAL_MISSING"), ("busy", busy, idle, "PRE_NOT_IDLE"),
        ("late_busy", None, busy, "FINAL_NOT_IDLE"), ("bad_json", "{", idle, "PRE_INVALID")]:
        probe("B1J_87034", "ready_"+case, value, reason, late=late)
    for case, value, reason, late, change in [
        ("idle", idle, "OK", None, None),
        ("busy", busy, "PRE_NOT_IDLE", None, None),
        ("malformed", "{", "PRE_INVALID", None, None),
        ("missing_both", None, "PRE_MISSING", None, "absent"),
        ("no_closure", idle, "EVIDENCE_UNREADABLE", None, "absent"),
        ("empty_closure", idle, "CLOSURE_EMPTY", None, "empty"),
        ("missing_positive", None, "PRE_MISSING", None, None),
        ("active", conflict, "PRE_ACTIVE_OR_UNKNOWN", None, None),
        ("one_negative", idle, "DECISION_UNCONFIRMED", None, "negative"),
        ("idle_then_busy", idle, "FINAL_NOT_IDLE", busy, None),
        ("busy_then_idle", busy, "PRE_NOT_IDLE", idle, None)]:
        probe("B1J_87021", "started_"+case, value, reason, late=late, change=change)
    for after in ("FINAL_NOT_IDLE", "FINAL_MISSING", "DECISION_UNCONFIRMED", "SUMMARY_MISMATCH",
                  "RUN_MISMATCH", "DECISION_SET_MISMATCH"):
        probe("B1J_87021", "post_"+after, idle, "OK", after=after)
