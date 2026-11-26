#!/usr/bin/env python3
"""XR-T1/XR-T2 production-gate tests for Explorer readiness recovery."""
from __future__ import annotations

import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "scripts/c3"), str(ROOT / "scripts/c4")]

from run_c4_1_c1_real_capture import (
    explorer_running_confirmed,
    navigation_readiness_failures,
    parse_control_response,
)


def check(value: bool, message: str) -> None:
    if not value:
        raise AssertionError(message)


def ready_observation() -> dict[str, object]:
    return {
        "slam_state": 3,
        "planner_state": 3,
        "controller_state": 3,
        "bt_navigator_state": 3,
        "occupancy_message_count": 1,
        "raw_costmap_message_count": 1,
        "global_costmap_message_count": 1,
        "local_costmap_message_count": 1,
        "navigate_to_pose_server_ready": True,
        "clock_advancing": True,
        "map_to_odom_transform_status": "AVAILABLE",
        "odom_to_base_footprint_transform_status": "AVAILABLE",
        "map_to_base_footprint_transform_status": "AVAILABLE",
        "benchmark_process_alive": True,
    }


def main() -> int:
    tests: dict[str, object] = {}

    # XR-T1: each instruction-mandated readiness/control branch exercises production code.
    value = ready_observation()
    check(navigation_readiness_failures(value) == [], "complete readiness rejected")

    inactive_bt = dict(value, bt_navigator_state=2)
    check("BT_NAVIGATOR_STATE_NOT_ACTIVE" in navigation_readiness_failures(inactive_bt),
          "inactive BT navigator accepted")

    action_missing = dict(value, navigate_to_pose_server_ready=False)
    check("NAVIGATE_TO_POSE_SERVER_NOT_READY" in navigation_readiness_failures(action_missing),
          "missing action server accepted")

    global_cost_missing = dict(value, global_costmap_message_count=0)
    check("GLOBAL_COSTMAP_MESSAGE_COUNT_ZERO" in navigation_readiness_failures(global_cost_missing),
          "missing Explorer global Costmap accepted")

    local_cost_missing = dict(value, local_costmap_message_count=0)
    check("LOCAL_COSTMAP_MESSAGE_COUNT_ZERO" in navigation_readiness_failures(local_cost_missing),
          "missing Explorer local Costmap accepted")

    clock_stopped = dict(value, clock_advancing=False)
    check("CLOCK_NOT_ADVANCING" in navigation_readiness_failures(clock_stopped),
          "stopped simulator clock accepted")

    accepted_not_running = parse_control_response(
        "Exploration start accepted [state=idle, accepted=true, scheduled=false]")
    check(not explorer_running_confirmed(accepted_not_running),
          "accepted response without RUNNING granted confirmation")
    running = parse_control_response(
        "Exploration started [state=running, accepted=true, scheduled=false]")
    check(explorer_running_confirmed(running), "valid immediate Start rejected")
    tests["XR-T1"] = {"status": "PASS", "assertions": 8}

    # XR-T2: production parsing remains fail-closed for malformed/unsafe control output.
    check(not explorer_running_confirmed(parse_control_response("exit code 0")),
          "process exit code substituted for control semantics")
    scheduled = parse_control_response(
        "Exploration scheduled [state=running, accepted=true, scheduled=true]")
    check(not explorer_running_confirmed(scheduled), "scheduled Start accepted as immediate")
    tests["XR-T2"] = {"status": "PASS", "assertions": 2}

    print(json.dumps({
        "schema": "tag_ch2_explorer_readiness_recovery_test_v1",
        "task_id": "TAG_CH2-C4-3-C2-A-EXPLORER-READINESS-RECOVERY",
        "status": "PASS",
        "evidence_type": "SYNTHETIC_TEST_ONLY",
        "tests": tests,
    }, sort_keys=True))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as error:
        print(json.dumps({"status": "FAIL", "error": f"{type(error).__name__}: {error}"}),
              file=sys.stderr)
        raise SystemExit(1)
