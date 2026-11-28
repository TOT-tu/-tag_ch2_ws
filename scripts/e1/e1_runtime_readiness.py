#!/usr/bin/env python3
"""Read-only pre-Start readiness gate for the E1 controlled runtime."""
from __future__ import annotations

import argparse
import json
import time
from pathlib import Path


ACTIVE = 3


def atomic_json(path: Path, value: dict) -> None:
    temporary = path.with_name(path.name + ".tmp")
    temporary.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n")
    temporary.replace(path)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--timeout-s", type=float, default=180.0)
    args = parser.parse_args()

    import rclpy
    from lifecycle_msgs.srv import GetState
    from nav2_msgs.action import ComputePathToPose, NavigateToPose
    from nav_msgs.msg import OccupancyGrid
    from rclpy.action import ActionClient
    from rclpy.time import Time
    from rosgraph_msgs.msg import Clock
    from tf2_ros import Buffer, TransformListener

    rclpy.init(args=None)
    node = rclpy.create_node("tag_ch2_e1_readiness_guard")
    counts = {"occupancy": 0, "global_costmap": 0, "local_costmap": 0}
    clock = {"first": None, "last": None, "last_advance_steady_ns": None}
    node.create_subscription(
        OccupancyGrid, "/map", lambda _: counts.__setitem__("occupancy", counts["occupancy"] + 1), 10)
    node.create_subscription(
        OccupancyGrid, "/global_costmap/costmap",
        lambda _: counts.__setitem__("global_costmap", counts["global_costmap"] + 1), 10)
    node.create_subscription(
        OccupancyGrid, "/local_costmap/costmap",
        lambda _: counts.__setitem__("local_costmap", counts["local_costmap"] + 1), 10)

    def observe_clock(message: Clock) -> None:
        value = message.clock.sec * 1_000_000_000 + message.clock.nanosec
        if clock["first"] is None:
            clock["first"] = value
        if clock["last"] is not None and value > clock["last"]:
            clock["last_advance_steady_ns"] = time.monotonic_ns()
        clock["last"] = value

    node.create_subscription(Clock, "/clock", observe_clock, 10)
    tf_buffer = Buffer()
    TransformListener(tf_buffer, node, spin_thread=False)
    navigate = ActionClient(node, NavigateToPose, "/navigate_to_pose")
    planner = ActionClient(node, ComputePathToPose, "/compute_path_to_pose")
    lifecycle = {
        name: node.create_client(GetState, f"/{name}/get_state")
        for name in ("slam_toolbox", "planner_server", "controller_server", "bt_navigator")
    }
    states: dict[str, int | None] = {name: None for name in lifecycle}
    deadline = time.monotonic() + args.timeout_s
    result: dict = {}
    try:
        while time.monotonic() < deadline:
            rclpy.spin_once(node, timeout_sec=0.05)
            for name, client in lifecycle.items():
                if states[name] == ACTIVE or not client.service_is_ready():
                    continue
                future = client.call_async(GetState.Request())
                rclpy.spin_until_future_complete(node, future, timeout_sec=1.0)
                if future.done() and future.result() is not None:
                    states[name] = int(future.result().current_state.id)
            transforms = {}
            for key, target, source in (
                ("map_to_odom", "map", "odom"),
                ("odom_to_base", "odom", "base_footprint"),
                ("map_to_base", "map", "base_footprint"),
            ):
                try:
                    tf_buffer.lookup_transform(target, source, Time())
                    transforms[key] = True
                except Exception:
                    transforms[key] = False
            clock_fresh = (
                clock["last_advance_steady_ns"] is not None and
                time.monotonic_ns() - clock["last_advance_steady_ns"] <= 2_000_000_000)
            result = {
                "schema": "tag_ch2_e1_runtime_readiness_v1",
                "lifecycle_states": states,
                "message_counts": counts,
                "clock_first_ns": clock["first"],
                "clock_last_ns": clock["last"],
                "clock_advancing": bool(
                    clock_fresh and clock["first"] is not None and clock["last"] > clock["first"]),
                "transforms": transforms,
                "compute_path_to_pose_ready": planner.server_is_ready(),
                "navigate_to_pose_ready": navigate.server_is_ready(),
                "planner_goal_submission_count": 0,
                "navigate_goal_submission_count": 0,
            }
            failures = []
            failures += [f"{name.upper()}_NOT_ACTIVE" for name, state in states.items() if state != ACTIVE]
            failures += [f"{name.upper()}_MISSING" for name, count in counts.items() if count <= 0]
            if not result["clock_advancing"]:
                failures.append("CLOCK_NOT_ADVANCING")
            failures += [f"TF_{name.upper()}_MISSING" for name, ready in transforms.items() if not ready]
            if not result["compute_path_to_pose_ready"]:
                failures.append("COMPUTE_PATH_TO_POSE_NOT_READY")
            if not result["navigate_to_pose_ready"]:
                failures.append("NAVIGATE_TO_POSE_NOT_READY")
            result["failures"] = failures
            result["status"] = "PASS" if not failures else "WAITING"
            if not failures:
                atomic_json(args.output, result)
                print("E1_RUNTIME_READINESS_PASS")
                return 0
        result["status"] = "FAIL"
        atomic_json(args.output, result)
        print("E1_RUNTIME_READINESS_FAIL: " + ",".join(result.get("failures", [])))
        return 1
    finally:
        node.destroy_node()
        rclpy.shutdown()


if __name__ == "__main__":
    raise SystemExit(main())
