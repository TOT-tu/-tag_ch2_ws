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
    args = parser.parse_args()
    deadline = time.monotonic() + args.duration_s
    reason = "TIME_BUDGET"
    while time.monotonic() < deadline:
        if not Path(f"/proc/{args.pid}").exists():
            reason = "EXPLORER_PROCESS_EXITED"
            break
        try:
            summary = analyze(args.evidence_root)
            args.output.write_text(json.dumps(summary, indent=2, sort_keys=True) + "\n")
            stats = summary["statistics"]
            if stats["longest_consecutive_strict_successes"] >= 3 and stats["refined_navigation_success_count"] >= 1:
                reason = "ACCEPTANCE_TARGET"
                break
            if stats["redecision_exhausted_observed"]:
                reason = "REDECISION_EXHAUSTED"
                break
            if stats["formal_decision_request_count"] >= 15 or stats["planner_submission_count"] >= 45 or stats["navigate_submission_count"] >= 10:
                reason = "GLOBAL_BUDGET"
                break
        except (FileNotFoundError, json.JSONDecodeError, KeyError, ValueError):
            pass
        time.sleep(0.5)
    args.evidence_root.joinpath("runtime_stop_trigger.json").write_text(json.dumps({
        "reason": reason, "monotonic_ns": time.monotonic_ns(),
    }, indent=2) + "\n")
    print(reason)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
