"""Read-only V6.33J audit. Run with python3 -B from Algorithm checkout."""
import csv
import gzip
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
from collections import defaultdict

if not __debug__:
    raise RuntimeError("assertions required")
home = Path.home()
stage = home / "TAG_CH2_V633I"
readback = stage / "readback"
sha = lambda data: hashlib.sha256(data).hexdigest()
load = lambda path: json.loads(path.read_bytes())
registry = load(home / "TAG_CH2_RUN_ID_REGISTRY.json")["reservations"]


def graphics(lines):
    starts = [(i, m[1], int(m[2])) for i, s in enumerate(lines, 1)
              if (m := re.search(r"\[(rviz2-\d+)\]: process started with pid \[(\d+)\]", s))]
    if len(starts) != 1:
        return "UNKNOWN"
    start, label, pid = starts[0]
    signal = [i for i, s in enumerate(lines, 1)
              if f"[{label}]" in s and "signal_handler(SIGINT/SIGTERM)" in s]
    exits = [(i, s) for i, s in enumerate(lines, 1)
             if f"[{label}]: process has " in s and re.search(rf"\[pid {pid}[,\]]", s)]
    if not signal or len(exits) != 1 or not start < signal[0] < exits[0][0]:
        return "UNKNOWN"
    end, line = exits[0]
    if "process has died" in line and "exit code -11," in line:
        code = "-11"
    elif "process has finished cleanly" in line:
        code = "clean"
    else:
        return "UNKNOWN"
    return pid, start, signal[0], end, code


def inspect_current(root, pid, lines):
    episode = root / "episode"
    entry = load(root.with_suffix(".identity.json"))["entry"]
    for key in ("run_id", "plan_key", "identity_sha256"):
        assert [r for r in registry if r.get(key) == entry[key]] == [entry]
    assert entry["output"] == str(root) and root.name.endswith(str(entry["run_id"]))
    run = entry["episode_id"]
    inner = load(episode / "critical_evidence_index.json")
    assert inner["run_id"] == run and inner["missing_required_files"] == ["runtime_stop_trigger.json"]
    outer = load(root / "critical_evidence_index.json")
    assert outer["run_id"] == str(entry["run_id"])
    counts = []
    for index, base in ((inner, episode), (outer, root)):
        checked = {k for k, v in index["files"].items() if v.get("sha256")}
        for key in checked:
            assert sha((base / key).read_bytes()) == index["files"][key]["sha256"], key
        prefix = "" if base == episode else "episode/"
        for key in ("readiness_only_result.json", "process_cleanup_summary.txt"):
            assert prefix + key in checked
        if root.name.startswith("B1J"):
            assert prefix + "oracle_cleanup_status.json" in checked
        counts.append(len(checked))
    assert {"benchmark.log", "process_cleanup_trace.jsonl"} <= inner["files"].keys()
    ready = load(root.with_suffix(".readiness_final.json"))
    assert ready["e1_result_sha256"] == sha((episode / "readiness_only_result.json").read_bytes())
    assert ready["status"] == "READY_NO_START" and ready["start_request_state"] == "NOT_SENT"
    assert ready["outer_cleanup_checks"] and all(ready["outer_cleanup_checks"].values())
    assert not (episode / "decision_navigation_closure_summary.json").exists()
    assert not (episode / "runtime_stop_trigger.json").exists()
    assert not any(episode.glob("decision_[0-9]*.json"))
    trace = defaultdict(list)
    for row in map(json.loads, (episode / "process_cleanup_trace.jsonl").read_text().splitlines()):
        trace[row["identity_file"]].append(row)
    expected = {"benchmark_process", "control_session", "metrics_collector", "nav_stall_observer",
                "explorer_launch", "explorer_process"}
    if root.name.startswith("B1J"):
        expected.update(("tag_ch2_launch", "tag_ch2_process"))
    assert set(trace) == {role + "_identity.json" for role in expected}
    zombies = []
    for file, events in trace.items():
        saved = load(episode / file)
        for row in events:
            for key in ("pid", "start_ticks", "exe"):
                assert row["identity"][key] == saved[key]
        assert events[-1]["event"] == "EMPTY"
        for m in events[-1]["members"]:
            assert m["state"] == "Z"
            zombies.append(file)
    bench = trace["benchmark_process_identity.json"]
    control = trace["control_session_identity.json"]
    for group, action, result in ((bench, "SIGINT", "SENT"), (control, "QUIT", "ACK")):
        assert [r["event"] for r in group] == ["BEFORE", "AFTER", "EMPTY"]
        assert all(r["action"] == action for r in group) and group[1]["result"] == result
        assert group[0]["monotonic_ns"] <= group[1]["monotonic_ns"] < group[2]["monotonic_ns"]
        assert not group[2]["members"]
    for event in bench[:2]:
        assert any(m["pid"] == pid and m["state"] != "Z" and m["pgid"] == event["identity"]["pgid"]
                   for m in event["members"])
    assert sum("process has died" in line for line in lines) == 1
    first_signal = next(i for i, line in enumerate(lines, 1) if "signal_handler(SIGINT/SIGTERM)" in line)
    assert first_signal == 366 and not any("process has died" in line for line in lines[:first_signal])
    rounds = load(episode / "persistent_lifecycle_gate_summary.json")["rounds"]
    assert [(r["phase"], r["passed"]) for r in rounds] == (
        [("INITIAL_WAIT", False)] * 11 + [("INITIAL_WAIT", True), ("FINAL_CONFIRMATION", True)])
    obs = load(episode / "nav_diagnostic/observer_shutdown.json")
    assert obs["flush_complete"] and obs["shutdown_observed"] and not obs["truncated"]
    assert load(episode / "nav_diagnostic/observer_ready.json")["run_id"] == run
    metrics = load(episode / "metrics/collector_status.json")
    assert metrics["shutdown_observed"] and metrics["status"] == "PASS" and metrics["samples"] > 0
    maps = episode / "metrics/full_map_artifacts"
    meta = load(maps / "cleanup_final.json")
    raw = (maps / "cleanup_final.int8.gz").read_bytes()
    pixels = gzip.decompress(raw)
    assert len(pixels) == meta["width"] * meta["height"] == meta["data_length"] > 0
    assert sha(raw) == meta["compressed_sha256"] and sha(pixels) == meta["data_sha256"]
    assert meta["run_id"] == run and meta["source_identity"]["episode_request_sha256"] == sha(
        (episode / "episode_request.json").read_bytes())
    identity = meta["source_identity"]
    assert [identity[k+"_runtime_sha"] for k in ("algorithm", "explorer")] == (stage / "freeze").read_text().splitlines()
    assert bench[-1]["monotonic_ns"] < meta["capture_monotonic_ns"] < control[0]["monotonic_ns"]
    container = load(root.with_suffix(".container_state.json"))[0]
    assert container["State"]["ExitCode"] == 0 and not container["State"]["OOMKilled"]
    text = root.with_suffix(".cleanup.txt").read_text()
    assert "run_exit=0 remove_exit=0 absent_exit=1" in text and "absent_verified=true" in text
    assert "id=" + container["Id"] in text and container["Id"] in root.with_suffix(".after_remove.log").read_text()
    assert not root.with_suffix(".blocked").exists()
    print("  index_hashed(E1,Capture)", counts, "roles", len(trace), "Z_only", zombies,
          "collector_samples", metrics["samples"], "verified_map_bytes", len(pixels),
          "SIGINT_to_benchmark_EMPTY_ms", round((bench[-1]["monotonic_ns"]-bench[0]["monotonic_ns"])/1e6, 2))
    if root.name.startswith("B1J"):
        events = trace["tag_ch2_process_identity.json"]
        assert events[0]["action"] == "SIGINT" and events[0]["monotonic_ns"] > control[-1]["monotonic_ns"]
        log = (episode / "tag_ch2_online.log").read_text()
        assert "process has finished cleanly [pid %d]" % events[0]["identity"]["pid"] in log
        print("  tag_ch2 SIGINT after benchmark EMPTY ms",
              round((events[0]["monotonic_ns"]-bench[-1]["monotonic_ns"])/1e6, 2))


def main():
    assert subprocess.check_output(["git", "-C", readback, "rev-parse", "HEAD"], text=True).strip() == (
        "9eee51fc2b34d3598a1bc255600377b938ac625d")
    manifest = subprocess.check_output(["git", "-C", readback, "show", "HEAD:TAG_CH2_V633I.sha256"], text=True)
    entries = {line.split()[1]: line.split()[0] for line in manifest.splitlines()}
    assert len(entries) == 229
    for name, digest in entries.items():
        assert sha((home / name).read_bytes()) == digest == sha((readback / name).read_bytes()), name
    print("229 original + saved GitHub readback matches")
    for name in ("B2O_87033", "B1J_87034"):
        subprocess.run([sys.executable, "-B", "gate.py", name[-5:], name], cwd=stage, check=True)
    print("run start_state pid start_line rviz_signal_line exit_line exit_code IMU_error GLSL_error EKF_count "
          "oracle_file oracle_summary closure_count runner_rc metric blocked other_deaths")
    for version, name in [("", "B1J_87021"), ("C", "B1J_87027"), ("E", "B2O_87029"), ("E", "B1J_87030"),
                          ("F", "B2O_87031"), ("F", "B1J_87032"), ("I", "B2O_87033"), ("I", "B1J_87034")]:
        root = home / ("TAG_CH2_V633" + version) / "runs" / name
        d = root / "episode"
        lines = (d / "benchmark.log").read_text().splitlines()
        result = graphics(lines)
        assert result != "UNKNOWN", name
        pid, start, signal, end, code = result
        moved = lines.copy()
        moved.insert(signal-1, moved.pop(end-1))
        assert graphics(moved) == "UNKNOWN"
        swapped = lines.copy()
        swapped[end-1] = swapped[end-1].replace(f"pid {pid}", "pid 999999")
        assert graphics(swapped) == "UNKNOWN"
        errors = [sum(token in s for s in lines[:signal-1]) for token in (
            "rviz_imu_plugin/Imu' failed", "active samplers with a different type", "Failed to meet update rate")]
        other = [s.split("]:")[0].split("[")[-1] for s in lines if "process has died" in s and "[rviz2-" not in s]
        index = d/"critical_evidence_index.json"
        if name.endswith("027"):
            assert not index.exists() and "bounded termination failed" in (d/"process_cleanup_summary.txt").read_text()
        else:
            files = load(index)["files"]
            assert files and all(sha((d/key).read_bytes()) == record["sha256"] for key, record in files.items())
        fields = dict(s.split("=", 1) for s in (d/"process_cleanup_summary.txt").read_text().splitlines() if "=" in s)
        raw = d / "oracle_cleanup_status.json"
        oracle = load(raw) if raw.exists() else {}
        closure = d / "decision_navigation_closure_summary.json"
        decisions = load(closure)["decisions"] if closure.exists() else None
        rc = load(d / "runner_invocation_status.json")["runner_exit_code"]
        metric = d / "metrics/episode_metric_admission.json"
        admission = load(metric)["metric_admission_status"] if metric.exists() else "-"
        blocked = root.with_suffix(".blocked").exists()
        if blocked:
            assert "HOLD" in root.with_suffix(".blocked").read_text()
        print(name, fields["start_request_state"], *result, *errors, oracle.get("status", "-"),
              fields["oracle_cleanup"], len(decisions) if decisions is not None else "-", rc, admission, blocked, other)
        if name in ("B1J_87021", "B1J_87027", "B2O_87031"):
            assert fields["start_request_state"] == "SENT_CONFIRMED"
            stop = load(d/"cleanup_stop.log")
            assert stop["ok"] and stop["response"]["accepted"] and stop["idle"]["confirmed"]
            assert stop["idle"]["state"]["state"] == "idle"
            if name.startswith("B1J"):
                assert decisions and all(r["query_cleanup_confirmed"] is True for r in decisions)
                assert fields["oracle_cleanup"] == "CONFIRMED"
            if name.endswith("027"):
                assert (rc, admission, blocked) == (137, "NOT_ADMITTED", True)
            else:
                assert (rc, admission, blocked) == (0, "PASS", False)
        else:
            assert fields["start_request_state"] == "NOT_SENT"
            if name.endswith("032"):
                assert blocked and rc and fields["cleanup_benchmark_process"] == "CLEANUP_UNCONFIRMED"
                assert not oracle and admission == "NOT_ADMITTED"
            else:
                assert not rc and not blocked and decisions is None
                if name.startswith("B1J"):
                    assert fields["oracle_cleanup"] == "NOT_VERIFIED"
                assert load(root.with_suffix(".readiness_final.json"))["status"] == "READY_NO_START"
        if name.startswith("B2O"):
            assert not oracle and fields["oracle_cleanup"] == "NOT_APPLICABLE"
        elif not name.endswith("032"):
            assert oracle["status"] == "ORACLE_IDLE_CONFIRMED" and oracle["active_decision"] is False
        if version == "I":
            assert code == "-11" and all(errors)
            inspect_current(root, pid, lines)
    slots = list(csv.DictReader(Path("docs/chapter2/第二章60局实验槽位_未冻结.csv").open()))
    assert len(slots) == 60 and all(r["status"] == "NOT_RUN" and not r["run_id"] for r in slots)
    print("Historical checks reproduced. 16 ordering/PID negative controls. Formal slots 0/60.")


if __name__ == "__main__":
    main()
