#!/usr/bin/env python3
"""Read and validate the effective ROS parameters before Explorer START.

The production path uses ``read_from_ros``.  The small validation helpers are
also injectable so the isolated tests exercise the same gate decisions.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import pathlib
import time
from dataclasses import dataclass
from typing import Any, Callable, Iterable

import yaml


@dataclass(frozen=True)
class ExpectedParameter:
    name: str
    ros_type: str
    value: Any


def _spec(name: str, value: Any) -> ExpectedParameter:
    if isinstance(value, bool):
        ros_type = "bool"
    elif isinstance(value, int) and not isinstance(value, bool):
        ros_type = "integer"
    elif isinstance(value, float):
        ros_type = "double"
    elif isinstance(value, str):
        ros_type = "string"
    else:
        raise TypeError(f"unsupported expected parameter type: {name}={value!r}")
    return ExpectedParameter(name, ros_type, value)


def _yaml_parameters(path: pathlib.Path) -> dict[str, Any]:
    document = yaml.safe_load(path.read_text(encoding="utf-8")) or {}
    return dict(document["frontier_explorer"]["ros__parameters"])


def expected_parameters(
    mode: str,
    explorer_yaml: pathlib.Path,
    e2_configuration: pathlib.Path,
    source_revision: str,
    run_id: str,
    output_directory: str,
) -> dict[str, list[ExpectedParameter]]:
    """Build expected values from the production YAML, E2 contract and launch overrides."""
    if mode not in {"ORIGINAL_MRTSP", "HEURISTIC_DP_ONLINE"}:
        raise ValueError(f"unsupported algorithm mode: {mode}")
    explorer = _yaml_parameters(explorer_yaml)
    explorer.update({
        "use_sim_time": True,
        "autostart": False,
        "episode_boundary_observation_enabled": True,
        "episode_boundary_episode_id": run_id,
        "episode_boundary_event_topic": "/explore/episode_boundary_event",
    })
    result = {"/frontier_explorer": [_spec(k, explorer[k]) for k in sorted(explorer)]}
    if mode == "ORIGINAL_MRTSP":
        return result

    config = json.loads(e2_configuration.read_text(encoding="utf-8"))
    algorithm = config["algorithms"][mode]
    algorithm_values: dict[str, Any] = {
        "use_sim_time": True,
        "run_id": 1,
        "required_source_revision": source_revision,
        "output_directory": output_directory,
        "planner_action_name": "/compute_path_to_pose",
        "planner_id": "GridBased",
        "planner_use_start": True,
        "max_candidates": algorithm["max_candidates"],
        "planning_horizon": algorithm["planning_horizon"],
        "query_budget": algorithm["query_budget"],
        "episode_query_budget": 450,
        "dp_budget": algorithm["dp_budget"],
        "phase1_alpha": algorithm["phase1_alpha"],
        "max_refreezes": 0,
        "distance_weight": 1.0,
        "sensor_range_m": 1.5,
        "gain_exponent": 1.0,
        "cost_epsilon": 1.0e-9,
        "corridor_half_width_m": 0.5,
        "occupied_threshold": 65,
        "risk_weight_occupied": 0.4,
        "risk_weight_unknown": 0.2,
        "risk_weight_navigation_cost": 0.4,
        "decision_cycle_duration_s": 24.0,
        "cost_max_age_s": 24.0,
        "risk_max_age_s": 24.0,
        "prepare_timeout_s": 5.0,
        "server_wait_timeout_s": 5.0,
        "query_deadline_s": 10.0,
        "cleanup_timeout_s": 5.0,
        "oracle_query_wait_timeout_s": 16.0,
        "oracle_cleanup_wait_timeout_s": 6.0,
    }
    result["/tag_ch2_online_decision_node"] = [
        _spec(k, algorithm_values[k]) for k in sorted(algorithm_values)
    ]
    return result


def compare_parameters(
    expected: Iterable[ExpectedParameter],
    actual: dict[str, tuple[str, Any]],
    float_tolerance: float = 1.0e-9,
) -> list[dict[str, Any]]:
    results = []
    for item in expected:
        actual_type, actual_value = actual.get(item.name, ("NOT_SET", None))
        matches = actual_type == item.ros_type
        if matches and item.ros_type == "double":
            matches = abs(float(actual_value) - float(item.value)) <= float_tolerance
        elif matches:
            matches = actual_value == item.value
        results.append({
            "name": item.name,
            "expected_type": item.ros_type,
            "actual_type": actual_type,
            "expected_value": item.value,
            "actual_value": actual_value,
            "status": "PASS" if matches else "FAIL",
            "reason": "MATCH" if matches else (
                "MISSING" if actual_type == "NOT_SET" else "TYPE_OR_VALUE_MISMATCH"
            ),
        })
    return results


def _parameter_value(value: Any) -> tuple[str, Any]:
    type_id = int(value.type)
    if type_id == 1:
        return "bool", value.bool_value
    if type_id == 2:
        return "integer", value.integer_value
    if type_id == 3:
        return "double", value.double_value
    if type_id == 4:
        return "string", value.string_value
    return "NOT_SET", None


def read_from_ros(node_name: str, expected: dict[str, list[ExpectedParameter]], timeout_s: float) -> tuple[str, dict[str, Any]]:
    import rclpy
    from rclpy.parameter_client import AsyncParameterClient

    node = rclpy.create_node("tag_ch2_prestart_parameter_gate")
    started = time.monotonic_ns()
    try:
        names = {name for group in expected.values() for item in group for name in [item.name]}
        required_nodes = set(expected)
        payload: dict[str, Any] = {
            "parameter_results": {},
            "node_identities": sorted(required_nodes),
        }
        for target, group in expected.items():
            client = AsyncParameterClient(node, target)
            if not client.wait_for_services(timeout_sec=timeout_s):
                raise TimeoutError(f"NODE_IDENTITY_OR_PARAMETER_SERVICE_TIMEOUT:{target}")
            future = client.get_parameters([item.name for item in group])
            rclpy.spin_until_future_complete(node, future, timeout_sec=timeout_s)
            if not future.done() or future.exception() is not None:
                raise TimeoutError(f"PARAMETER_READ_TIMEOUT:{target}")
            values = future.result().values
            actual = {item.name: _parameter_value(value) for item, value in zip(group, values)}
            payload["parameter_results"][target] = compare_parameters(group, actual)
        flat = [entry for values in payload["parameter_results"].values() for entry in values]
        payload["all_required_parameters_verified"] = all(entry["status"] == "PASS" for entry in flat)
        payload["status"] = "PASS" if payload["all_required_parameters_verified"] else "FAIL"
        payload["readback_started_monotonic_ns"] = started
        payload["readback_completed_monotonic_ns"] = time.monotonic_ns()
        return ("PASS" if payload["status"] == "PASS" else "FAIL", payload)
    finally:
        node.destroy_node()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--mode", required=True, choices=["ORIGINAL_MRTSP", "HEURISTIC_DP_ONLINE"])
    parser.add_argument("--explorer-yaml", required=True, type=pathlib.Path)
    parser.add_argument("--e2-configuration", required=True, type=pathlib.Path)
    parser.add_argument("--source-revision", required=True)
    parser.add_argument("--run-id", required=True)
    parser.add_argument("--output-directory", required=True)
    parser.add_argument("--output", required=True, type=pathlib.Path)
    parser.add_argument("--timeout-s", type=float, default=15.0)
    args = parser.parse_args()
    expected = expected_parameters(args.mode, args.explorer_yaml, args.e2_configuration,
                                   args.source_revision, args.run_id, args.output_directory)
    try:
        import rclpy
        rclpy.init()
        try:
            status, payload = read_from_ros("/frontier_explorer", expected, args.timeout_s)
        finally:
            rclpy.shutdown()
    except Exception as exc:  # noqa: BLE001 - persist the actual gate failure
        payload = {
            "status": "FAIL",
            "all_required_parameters_verified": False,
            "error": f"{type(exc).__name__}:{exc}",
            "readback_started_monotonic_ns": time.monotonic_ns(),
            "readback_completed_monotonic_ns": time.monotonic_ns(),
            "node_identities": sorted(expected),
        }
        status = "FAIL"
    payload.update({
        "schema": "tag_ch2_prestart_parameter_readback_v1",
        "run_id": args.run_id,
        "algorithm_id": args.mode,
        "explorer_source_sha": args.source_revision,
        "parameter_spec_count": sum(len(group) for group in expected.values()),
    })
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(status)
    return 0 if status == "PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())
