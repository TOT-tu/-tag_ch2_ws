#!/usr/bin/env python3
"""Consume JSON emitted by the production C++ action serializer."""
from __future__ import annotations

import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "scripts" / "c3"))


def require(value: bool, message: str) -> None:
    if not value:
        raise RuntimeError(message)


def main() -> int:
    path = Path("c3_action_evidence_cases.json")
    data = json.loads(path.read_text())
    require({item["case"] for item in data} == {
        "SUCCESS", "NO_VALID_PATH", "PLANNER_TIMEOUT", "CLIENT_TIMEOUT_LATE_SUCCESS",
        "NO_OBSERVED_RESULT"}, "unexpected C++ evidence cases")
    by_case = {item["case"]: item["action"] for item in data}
    for action in by_case.values():
        require(isinstance(action["timeout_locked"], bool), "timeout_locked type")
        require(isinstance(action["cleanup_status"], int), "cleanup type")
        require(isinstance(action["cancel_requested"], bool), "cancel type")
    require(by_case["SUCCESS"]["observed_action_terminal"] == "SUCCEEDED" and
            by_case["SUCCESS"]["observed_planner_error_code"] == 0 and
            by_case["SUCCESS"]["effective_query_status"] == "SUCCESS" and
            by_case["SUCCESS"]["cleanup_status"] == 0, "C++ SUCCESS evidence mismatch")
    require(by_case["NO_VALID_PATH"]["observed_action_terminal"] == "ABORTED" and
            by_case["NO_VALID_PATH"]["observed_planner_error_code"] == 208 and
            by_case["NO_VALID_PATH"]["effective_query_status"] == "NO_VALID_PATH", "C++ NO_VALID_PATH mismatch")
    require(by_case["PLANNER_TIMEOUT"]["observed_action_terminal"] == "ABORTED" and
            by_case["PLANNER_TIMEOUT"]["observed_planner_error_code"] == 207 and
            by_case["PLANNER_TIMEOUT"]["timeout_locked"] is False and
            by_case["PLANNER_TIMEOUT"]["cleanup_status"] == 0, "Planner TIMEOUT mismatch")
    require(by_case["CLIENT_TIMEOUT_LATE_SUCCESS"]["observed_action_terminal"] == "SUCCEEDED" and
            by_case["CLIENT_TIMEOUT_LATE_SUCCESS"]["observed_planner_error_code"] == 0 and
            by_case["CLIENT_TIMEOUT_LATE_SUCCESS"]["timeout_locked"] is True and
            by_case["CLIENT_TIMEOUT_LATE_SUCCESS"]["effective_query_status"] == "TIMEOUT" and
            by_case["CLIENT_TIMEOUT_LATE_SUCCESS"]["cleanup_status"] == 3, "client TIMEOUT mismatch")
    require(by_case["NO_OBSERVED_RESULT"]["observed_action_terminal"] is None and
            by_case["NO_OBSERVED_RESULT"]["observed_planner_error_code"] is None and
            by_case["NO_OBSERVED_RESULT"]["action_terminal_confirmed"] is False,
            "unobserved result was not null")
    print("PASS T12_cpp_production_json_consumed_by_python")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
