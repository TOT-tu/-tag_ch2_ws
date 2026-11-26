#!/usr/bin/env python3
"""Offline acceptance tests for the simplified single-episode capture gate."""
from __future__ import annotations

import json
import shutil
import subprocess
import tempfile
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "scripts" / "c3"))
from run_c4_1_c1_real_capture import (  # noqa: E402
    capture_window_is_valid, final_capture_status, inspect_problem,
    simplified_candidate_count_eligible,
    owned_process_alive,
)

HIST = Path("/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02")
PROBLEM = next(HIST.glob("problem_*/"))


def check(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> int:
    with tempfile.TemporaryDirectory(prefix="tagch2-single-episode-") as td:
        root = Path(td) / "capture"
        problem = root / PROBLEM.name
        problem.parent.mkdir(parents=True)
        shutil.copytree(PROBLEM, problem)
        event = json.loads(json.dumps({
            "problem_id": json.loads((problem / "problem_manifest.json").read_text())["problem_id"],
            "export_status": "C1_FIXED_PROBLEM_CAPTURED",
            "frozen_roundtrip_verified": True,
            "freeze_elapsed_since_capture_start": 4.0,
            "export_completed_elapsed_since_capture_start": 5.0,
        }))
        (root / "capture_events.jsonl").write_text(json.dumps(event) + "\n")

        # Production inspection path: an existing strict C1 M=2 problem is
        # accepted by the simplified 2..4 range when the real exporter timing
        # fields are present.
        record = inspect_problem(
            problem, configured_planning_horizon=4, simplified_pilot=True,
            min_candidate_count=2, max_candidate_count=4)
        check(record["strict_c1_valid"], "existing strict C1 problem did not validate")
        check(record["target_m_match"], "M=2 was not accepted by simplified range")
        check(record["capture_window_match"], "valid exporter timing was rejected")
        check(record["is_strict_target"], "eligible problem was not selected")
        for count in (1, 5):
            check(not simplified_candidate_count_eligible(count), f"M={count} was incorrectly accepted")
        for count in (2, 3, 4):
            check(simplified_candidate_count_eligible(count), f"M={count} was incorrectly rejected")
        check(capture_window_is_valid(4.0, 5.0), "valid window rejected")
        check(not capture_window_is_valid(5.0, 4.0), "reversed window accepted")
        check(not capture_window_is_valid(89.0, 91.0), "out-of-window export accepted")
        proc = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(0.2)"])
        entry = ("benchmark", proc, None)
        check(owned_process_alive(entry), "live owned process was reported dead")
        proc.wait(timeout=2)
        check(not owned_process_alive(entry), "exited owned process was reported alive")

        # Boundary rules are evaluated by the same production predicate.
        check(final_capture_status(
            target_problem_obtained=True, started=True, stop_passed=True,
            active_nonterminal=False, limits_passed=True) ==
            "CAPTURE_COMPLETED_WITH_ELIGIBLE_PROBLEM", "eligible status mismatch")
        check(final_capture_status(
            target_problem_obtained=False, started=True, stop_passed=True,
            active_nonterminal=False, limits_passed=True) ==
            "NO_ELIGIBLE_CAPTURE", "zero eligible status mismatch")
        check(final_capture_status(
            target_problem_obtained=False, started=True, stop_passed=False,
            active_nonterminal=False, limits_passed=True) ==
            "SAFETY_GATE_BLOCKED", "unsafe cleanup was not blocked")
    print("C4_3_SINGLE_EPISODE_CAPTURE_TESTS: PASS")
    print("SE-T1: PASS (production inspect_problem, M=2 in simplified range)")
    print("SE-T2: PASS (production final_capture_status and window predicate)")
    print("SE-T3: PASS (offline invocation gate; deployment identity checked separately before real run)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
