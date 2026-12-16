#!/usr/bin/env python3
"""Bounded monitor for production E1 decision evidence."""
from __future__ import annotations

import argparse
import json
import time
from pathlib import Path

from analyze_e1_runtime import analyze, atomic_json


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--evidence-root", required=True, type=Path)
    parser.add_argument("--duration-s", required=True, type=float)
    parser.add_argument("--pid", required=True, type=int)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--max-decisions", type=int, default=15)
    parser.add_argument("--max-planner-submissions", type=int, default=45)
    parser.add_argument("--max-navigate-submissions", type=int, default=10)
    parser.add_argument("--mode", choices=("E1_VALIDATION_MODE", "EXPERIMENT_MODE", "CALIBRATION_MODE"), default="E1_VALIDATION_MODE")
    parser.add_argument("--run-id", required=True)
    args = parser.parse_args()
    deadline = time.monotonic() + args.duration_s
    reason = "TIME_LIMIT_REACHED"
    explorer_stop_reason = None
    explorer_stop_event_observed = False
    explorer_stop_confidence = None
    parse_errors = 0
    evidence_error_keys = set()
    evidence_state = "EVIDENCE_COMPLETE"
    latest_summary = {}
    while time.monotonic() < deadline:
        if not Path(f"/proc/{args.pid}").exists():
            reason = "EXPLORER_PROCESS_EXITED"
            break
        try:
            summary = analyze(args.evidence_root, expected_run_id=args.run_id)
            latest_summary = summary
            atomic_json(args.output, summary)
            quality = summary.get("evidence_quality", {})
            if quality.get("state") == "EVIDENCE_DEGRADED":
                evidence_state = "EVIDENCE_DEGRADED"
                for item in quality.get("errors", []):
                    evidence_error_keys.add(json.dumps(item, sort_keys=True))
            stats = summary["statistics"]
            if args.mode == "E1_VALIDATION_MODE" and stats["longest_consecutive_strict_successes"] >= 3 and stats["refined_navigation_success_count"] >= 1:
                reason = "ACCEPTANCE_TARGET"
                break
            if args.mode in {"EXPERIMENT_MODE", "CALIBRATION_MODE"} and summary.get("episode_completion", {}).get("episode_complete") is True:
                reason = summary["episode_completion"]["termination_reason"]
                break
            if stats.get("recovery_exhausted_observed"):
                reason = "EXPLORATION_RECOVERY_EXHAUSTED"
                explorer_stop_reason = summary.get("episode_completion", {}).get(
                    "explorer_stop_reason") or "EXPLORATION_RECOVERY_EXHAUSTED"
                explorer_stop_event_observed = bool(stats.get("explorer_stop_event_observed"))
                explorer_stop_confidence = summary.get("episode_completion", {}).get(
                    "explorer_stop_confidence") or "LEGACY_LOG_EVIDENCE"
                break
            if stats.get("redecision_exhausted_observed"):
                reason = "REDECISION_EXHAUSTED"
                break
            if stats.get("explorer_stop_event_observed"):
                category = stats.get("explorer_stop_category")
                if category not in {"USER_OR_CONTROL_STOP", "INITIALIZATION", "NATURAL_EXPLORATION_COMPLETION"}:
                    explorer_stop_reason = stats.get("explorer_stop_reason")
                    explorer_stop_event_observed = True
                    explorer_stop_confidence = stats.get("explorer_stop_confidence")
                    reason = explorer_stop_reason or "EXPLORER_STOP_REQUESTED"
                    break
            if stats["formal_decision_request_count"] >= args.max_decisions or stats["planner_submission_count"] >= args.max_planner_submissions or stats["navigate_submission_count"] >= args.max_navigate_submissions:
                reason = "GLOBAL_BUDGET"
                break
        except (FileNotFoundError, json.JSONDecodeError, KeyError, ValueError, OSError) as error:
            parse_errors += 1
            # A monitor/analyzer read failure is evidence degradation, not a
            # reason to stop a healthy Explorer/Nav2 runtime.  Safety and
            # resource-stop paths are handled by their own runtime signals.
            evidence_state = "EVIDENCE_DEGRADED"
            evidence_error_keys.add(json.dumps({"status": "MONITOR_READ_ERROR", "error": str(error)}, sort_keys=True))
        time.sleep(0.5)
    validation_target_met = reason == "ACCEPTANCE_TARGET"
    episode_summary = None
    try:
        latest_summary = analyze(args.evidence_root, expected_run_id=args.run_id)
        episode_summary = latest_summary.get("episode_completion", {})
        quality = latest_summary.get("evidence_quality", {})
        if quality.get("state") == "EVIDENCE_DEGRADED":
            evidence_state = "EVIDENCE_DEGRADED"
            for item in quality.get("errors", []):
                evidence_error_keys.add(json.dumps(item, sort_keys=True))
    except (FileNotFoundError, json.JSONDecodeError, KeyError, ValueError):
        episode_summary = {}
    if explorer_stop_reason is None:
        explorer_stop_reason = episode_summary.get("explorer_stop_reason")
    if not explorer_stop_event_observed:
        explorer_stop_event_observed = bool(episode_summary.get("explorer_stop_event_observed"))
    if explorer_stop_confidence is None:
        explorer_stop_confidence = episode_summary.get("explorer_stop_confidence")
    complete = bool(
        args.mode in {"EXPERIMENT_MODE", "CALIBRATION_MODE"} and reason in {"FRONTIER_EXHAUSTED", "OURS_SATISFICING_STOP"} and
        episode_summary.get("episode_complete") is True)
    confidence = "CONFIRMED" if complete else "NOT_CONFIRMED"
    atomic_json(args.evidence_root / "runtime_stop_trigger.json", {
        "reason": reason, "termination_event": reason,
        "episode_complete": complete, "termination_confidence": confidence,
        "validation_target_met": validation_target_met,
        "exploration_phase_complete": episode_summary.get("exploration_phase_complete", False),
        "explorer_stop_reason": explorer_stop_reason,
        "explorer_stop_event_observed": explorer_stop_event_observed,
        "explorer_stop_confidence": explorer_stop_confidence,
        "explorer_stop_event_evidence_path": episode_summary.get("explorer_stop_evidence_path"),
        "expected_run_id": args.run_id,
        "observed_run_id": episode_summary.get("observed_run_id"),
        "run_identity_verified": episode_summary.get("run_identity_verified", False),
        "evidence_state": evidence_state,
        "scientific_metrics_admission": "NOT_GRANTED" if evidence_state == "EVIDENCE_DEGRADED" else "ELIGIBLE_FOR_REVIEW",
        "monitor_parse_error_count": parse_errors,
        "unique_evidence_error_count": len(evidence_error_keys),
        "monotonic_ns": time.monotonic_ns(),
    })
    print(reason)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
