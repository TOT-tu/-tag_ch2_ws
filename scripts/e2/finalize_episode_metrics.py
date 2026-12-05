#!/usr/bin/env python3
"""Finalize raw Episode metrics without replacing runner or analyzer status."""
from __future__ import annotations
import argparse
import json
import re
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/e1"))
from analyze_e1_runtime import analyze
from collect_episode_metrics import validate_completion_crosscheck


def _exit_code(path: Path):
    if not path.is_file():
        return None
    value = json.loads(path.read_text())
    for key in ("runner_exit_code", "exit_code", "returncode"):
        if key in value:
            return int(value[key])
    return None


def finalize_episode(root: Path, output: Path) -> dict:
    request_path = root / "episode_request.json"
    metrics_path = root / "metrics" / "episode_interval_metrics.json"
    events_path = root / "metrics" / "episode_boundary_events.jsonl"
    collector_status_path = root / "metrics" / "collector_status.json"
    runner_path = root / "runner_invocation_status.json"
    cleanup_path = root / "process_cleanup_summary.txt"
    reasons = []
    if not all(path.is_file() for path in (request_path, metrics_path, events_path, collector_status_path)):
        reasons.append("COLLECTOR_EVIDENCE_MISSING")
    request = json.loads(request_path.read_text()) if request_path.is_file() else {}
    metrics = json.loads(metrics_path.read_text()) if metrics_path.is_file() else {}
    collector = json.loads(collector_status_path.read_text()) if collector_status_path.is_file() else {}
    episode_id = request.get("episode_id")
    if episode_id != metrics.get("episode_id"):
        reasons.append("EPISODE_IDENTITY_MISMATCH")
    analysis = analyze(root) if (root / "frontier_explorer.log").is_file() or (root / "explorer.log").is_file() else {}
    completion = analysis.get("episode_completion", {})
    crosscheck = validate_completion_crosscheck(metrics, analysis)
    if crosscheck["status"] != "PASS":
        reasons.append("RETURN_IDENTITY_MISMATCH")
    runner_exit = _exit_code(runner_path)
    if runner_exit not in (None, 0):
        reasons.append("RUNNER_NONZERO_EXIT")
    collector_ok = collector.get("status") == "PASS" and collector.get("shutdown_observed") is True
    if not collector_ok:
        reasons.append("COLLECTOR_FINALIZATION_NOT_CONFIRMED")
    cleanup_ok = cleanup_path.is_file() and "PASS" in cleanup_path.read_text(errors="replace")
    if not cleanup_ok:
        reasons.append("CLEANUP_NOT_CONFIRMED")
    time_status = metrics.get("time_measurement_status", "NOT_MEASURED")
    distance_status = metrics.get("distance_measurement_status", "NOT_MEASURED")
    admitted = not reasons and completion.get("episode_complete") is True and completion.get("return_success") is True and completion.get("termination_confidence") == "CONFIRMED" and time_status == "PASS" and distance_status == "PASS"
    result = {
        "schema": "tag_ch2_episode_metric_admission_v1", "episode_id": episode_id,
        "runner_exit_code": runner_exit, "collector_status": collector.get("status", "NOT_MEASURED"),
        "raw_time_measurement_status": time_status, "raw_distance_measurement_status": distance_status,
        "analyzer_episode_complete": completion.get("episode_complete") is True,
        "analyzer_return_success": completion.get("return_success") is True,
        "analyzer_return_goal_uuid": completion.get("return_goal_uuid"),
        "analyzer_return_dispatch_id": completion.get("return_goal_dispatch_id"),
        "collector_return_goal_uuid": metrics.get("return_goal_uuid"),
        "collector_return_dispatch_id": metrics.get("return_dispatch_id"),
        "return_identity_crosscheck": crosscheck, "completion_validation": completion,
        "cleanup_validation": {"collector_closed": collector_ok, "process_cleanup_pass": cleanup_ok},
        "metric_admission_status": "PASS" if admitted else "NOT_ADMITTED",
        "episode_final_admission": "GRANTED_SYNTHETIC_ONLY" if admitted else "NOT_GRANTED",
        "rejection_reasons": sorted(set(reasons)),
        "raw_metrics": metrics,
    }
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(result, indent=2, sort_keys=True) + "\n")
    return result


def main():
    parser = argparse.ArgumentParser(); parser.add_argument("--episode-root", type=Path, required=True); parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    result = finalize_episode(args.episode_root, args.output)
    print(json.dumps({"metric_admission_status": result["metric_admission_status"], "rejection_reasons": result["rejection_reasons"]}, sort_keys=True))
    raise SystemExit(0 if result["metric_admission_status"] == "PASS" else 2)


if __name__ == "__main__":
    main()
