#!/usr/bin/env python3
"""Bounded monitor for production E1 decision evidence."""
from __future__ import annotations

import argparse
import json
import time
from pathlib import Path

from analyze_e1_runtime import analyze


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--evidence-root", required=True, type=Path)
    parser.add_argument("--duration-s", required=True, type=float)
    parser.add_argument("--pid", required=True, type=int)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--max-decisions", type=int, default=15)
    parser.add_argument("--max-planner-submissions", type=int, default=45)
    parser.add_argument("--max-navigate-submissions", type=int, default=10)
    parser.add_argument("--mode", choices=("E1_VALIDATION_MODE", "EXPERIMENT_MODE"), default="E1_VALIDATION_MODE")
    args = parser.parse_args()
    deadline = time.monotonic() + args.duration_s
    reason = "TIME_LIMIT_REACHED"
    parse_errors = 0
    while time.monotonic() < deadline:
        if not Path(f"/proc/{args.pid}").exists():
            reason = "EXPLORER_PROCESS_EXITED"
            break
        try:
            summary = analyze(args.evidence_root)
            args.output.write_text(json.dumps(summary, indent=2, sort_keys=True) + "\n")
            stats = summary["statistics"]
            if args.mode == "E1_VALIDATION_MODE" and stats["longest_consecutive_strict_successes"] >= 3 and stats["refined_navigation_success_count"] >= 1:
                reason = "ACCEPTANCE_TARGET"
                break
            if args.mode == "EXPERIMENT_MODE" and summary.get("episode_completion", {}).get("episode_complete") is True:
                reason = "FRONTIER_EXHAUSTED"
                break
            if stats.get("recovery_exhausted_observed"):
                reason = "EXPLORATION_RECOVERY_EXHAUSTED"
                break
            if stats.get("redecision_exhausted_observed"):
                reason = "REDECISION_EXHAUSTED"
                break
            if stats["formal_decision_request_count"] >= args.max_decisions or stats["planner_submission_count"] >= args.max_planner_submissions or stats["navigate_submission_count"] >= args.max_navigate_submissions:
                reason = "GLOBAL_BUDGET"
                break
        except (FileNotFoundError, json.JSONDecodeError, KeyError, ValueError):
            parse_errors += 1
            if parse_errors >= 40:
                reason = "INFRASTRUCTURE_FAILURE"
                break
        time.sleep(0.5)
    validation_target_met = reason == "ACCEPTANCE_TARGET"
    episode_summary = None
    try:
        episode_summary = analyze(args.evidence_root).get("episode_completion", {})
    except (FileNotFoundError, json.JSONDecodeError, KeyError, ValueError):
        episode_summary = {}
    complete = bool(
        args.mode == "EXPERIMENT_MODE" and reason == "FRONTIER_EXHAUSTED" and
        episode_summary.get("episode_complete") is True)
    confidence = "CONFIRMED" if complete else "NOT_CONFIRMED"
    args.evidence_root.joinpath("runtime_stop_trigger.json").write_text(json.dumps({
        "reason": reason, "termination_event": reason,
        "episode_complete": complete, "termination_confidence": confidence,
        "validation_target_met": validation_target_met,
        "exploration_phase_complete": episode_summary.get("exploration_phase_complete", False),
        "monotonic_ns": time.monotonic_ns(),
    }, indent=2) + "\n")
    print(reason)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
