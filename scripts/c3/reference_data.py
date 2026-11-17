"""C3-1 typed offline model, validation primitives, and deterministic outputs.

This module never talks to ROS.  It consumes a read-only C1 problem, a C2
reference context, and immutable per-query audit evidence.
"""
from __future__ import annotations

import csv
import hashlib
import json
import math
import os
from pathlib import Path
import tempfile
from typing import Any

import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "c2"))
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "verification"))
from c1_problem_reader import c1, plain, read_c1_problem
import reference_context


class ValidationError(ValueError):
    pass


STATUSES = {
    "SUCCESS", "NO_VALID_PATH", "TIMEOUT", "ACTION_FAILED", "CANCELED",
    "INVALID_RESULT", "CLEANUP_UNCONFIRMED", "BASELINE_MISMATCH",
    "NOT_QUERIED", "NOT_APPLICABLE",
}
L2_VALUES = {"L2_QUERY_VALID", "L2_BASELINE_VERIFIED", "REFERENCE_DATA_INVALID", "NOT_QUERIED"}
SUCCESS = "SUCCESS"


def fail(message: str) -> None:
    raise ValidationError(message)


def sha_bytes(value: bytes) -> str:
    return hashlib.sha256(value).hexdigest()


def canonical_id(value: Any) -> str:
    return sha_bytes(c1.encoded(c1.canonical(value)))


def strict_json(path: Path) -> Any:
    try:
        return c1.strict_json(path)
    except Exception as error:
        fail(f"invalid JSON {path}: {error}")


def finite(value: Any) -> bool:
    return isinstance(value, (int, float)) and not isinstance(value, bool) and math.isfinite(float(value))


def close(a: float, b: float, abs_tol: float = 1e-9, rel_tol: float = 1e-9) -> bool:
    return math.isclose(float(a), float(b), abs_tol=abs_tol, rel_tol=rel_tol)


def expected_edges(m: int) -> set[tuple[int, int]]:
    return {(0, j) for j in range(1, m + 1)} | {
        (i, j) for i in range(1, m + 1) for j in range(1, m + 1) if i != j
    }


def relation_identity(relation: dict[str, Any]) -> str:
    # C2 request generation binds the normalized C1 relation using the
    # repository's existing plain JSON encoding (not the problem_id canonical
    # float wrapper).  Reuse that exact identity for compatibility.
    return sha_bytes(c1.encoded(relation))


def _point(value: dict[str, Any]) -> tuple[float, float]:
    if not finite(value.get("x")) or not finite(value.get("y")):
        fail("path point is non-finite")
    return float(value["x"]), float(value["y"])


def distance(a: tuple[float, float], b: tuple[float, float]) -> float:
    return math.hypot(a[0] - b[0], a[1] - b[1])


def independent_path_cost(request: dict[str, Any], action: dict[str, Any], config: dict[str, Any]) -> dict[str, Any]:
    """Reproduce the REQUEST_ENDPOINT_ADJUSTED C++ contract independently."""
    raw_path = action.get("raw_path")
    if not isinstance(raw_path, list) or not raw_path:
        fail("successful action has no non-empty path_xy_polyline")
    frame = action.get("path_frame_id")
    if frame != request["start"]["frame_id"]:
        fail("path frame differs from request frame")
    path = [_point(point) for point in raw_path]
    start = _point(request["start"]); goal = _point(request["goal"])
    epsilon = float(config["cost_epsilon"])
    if epsilon < 0 or not math.isfinite(epsilon): fail("invalid cost epsilon")
    direct = distance(start, goal)
    length = sum(distance(path[index - 1], path[index]) for index in range(1, len(path)))
    if not math.isfinite(length): fail("non-finite path length")
    start_deviation = distance(start, path[0]); goal_deviation = distance(path[-1], goal)
    if direct > epsilon and (len(path) < 2 or length <= epsilon):
        fail("non-coincident path is degenerate")
    if direct <= epsilon and (start_deviation > epsilon or goal_deviation > epsilon):
        fail("coincident path endpoint mismatch")
    refined = start_deviation + length + goal_deviation
    gain = float(request["target_information_gain"])
    wd = float(config["distance_weight"]); sensor = float(config["sensor_range_m"])
    exponent = float(config["gain_exponent"])
    if min(wd, sensor, exponent) < 0 or not all(math.isfinite(x) for x in (gain, wd, sensor, exponent)):
        fail("invalid unified cost parameters")
    denominator = max(1.0, gain) ** exponent
    lower_length = direct
    lower_cost = wd * max(0.0, lower_length - sensor) / denominator
    refined_cost = wd * max(0.0, refined - sensor) / denominator
    if lower_length > refined + epsilon or lower_cost > refined_cost + epsilon:
        fail("lower bound is not verified")
    values = {
        "path_point_count": len(path), "path_polyline_length_m": length,
        "start_endpoint_deviation_m": start_deviation,
        "goal_endpoint_deviation_m": goal_deviation, "refined_length_m": refined,
        "lower_length_m": lower_length, "lower_cost": lower_cost,
        "reference_cost": refined_cost,
    }
    for value in values.values():
        if not finite(value): fail("independent cost is non-finite")
    return values


def load_inputs(problem_dir: Path, context_dir: Path, evidence_dir: Path) -> dict[str, Any]:
    """Strictly load C1, C2 Context, and immutable C2-3 evidence."""
    problem = read_c1_problem(problem_dir)
    context = Path(context_dir).resolve()
    try:
        context_report = reference_context.validate_context(context, problem.directory, controlled=True)
    except Exception as error:
        fail(f"C2 context validation failed: {error}")
    run = Path(evidence_dir) / "run"
    summary = strict_json(run / "run_result.json")
    if summary.get("problem_id") != problem.problem_id:
        fail("evidence problem_id does not match strict C1 loader")
    if summary.get("reference_context_id") != strict_json(context / "context_manifest.json")["reference_context_id"]:
        fail("evidence Context ID mismatch")
    problem.assert_source_unchanged()
    return {"problem": problem, "context": context, "context_report": context_report,
            "evidence": Path(evidence_dir), "summary": summary}


def build_edges(inputs: dict[str, Any]) -> list[dict[str, Any]]:
    problem = inputs["problem"]
    relations = [plain(value) for value in problem.loaded["relations"]]
    m = len(problem.loaded["candidates"]["candidates"])
    expected = expected_edges(m)
    relation_map: dict[tuple[int, int], dict[str, Any]] = {}
    for relation in relations:
        edge = (int(relation["source_node_id"]), int(relation["target_node_id"]))
        if edge in relation_map or edge not in expected: fail(f"invalid or duplicate C1 relation {edge}")
        relation_map[edge] = relation
        if relation_identity(relation) != relation_identity(relation): fail("unreachable identity check")
    if set(relation_map) != expected or len(relations) != m * m:
        fail("C1 M² directed relation coverage failed")
    values = plain(problem.loaded["configuration"]["values"])
    request_files = {}
    for path in inputs["evidence"].glob("run/controlled_request_*.json"):
        request = strict_json(path)
        request_files[(int(request["source_node_id"]), int(request["target_node_id"]))] = request
    audits = {}
    for path in inputs["evidence"].glob("run/query_*/controlled_query_audit.json"):
        audit = strict_json(path)
        edge = (int(audit["source_node_id"]), int(audit["target_node_id"]))
        if edge in audits: fail(f"duplicate attempt evidence for {edge}")
        audits[edge] = (path, audit)
    if set(request_files) != expected or set(audits) != expected:
        fail("evidence does not cover all C1 M² relations")
    edges = []
    for edge in sorted(expected):
        relation = relation_map[edge]; request = request_files[edge]; audit_path, audit = audits[edge]
        rid = relation_identity(relation)
        if request.get("relation_identity") != rid:
            fail(f"relation identity mismatch for {edge}")
        expected_context = inputs["summary"]["reference_context_id"]
        if request.get("problem_id") != problem.problem_id or request.get("reference_context_id") != expected_context:
            fail(f"request identity mismatch for {edge}")
        runtime = strict_json(inputs["context"] / "planner_runtime_configuration.json")
        if request.get("planner_configuration_identity") != runtime.get("configuration_identity"):
            fail(f"planner configuration identity mismatch for {edge}")
        if audit.get("problem_id") != problem.problem_id or audit.get("reference_context_id") != expected_context:
            fail(f"audit identity mismatch for {edge}")
        checks = {
            "source_node_id": int(request["source_node_id"]) == edge[0] == int(relation["source_node_id"]),
            "target_node_id": int(request["target_node_id"]) == edge[1] == int(relation["target_node_id"]),
            "frame_id": request["start"]["frame_id"] == relation["frame_id"] == request["goal"]["frame_id"],
            "planner_id": request["planner_id"] == relation["planner_id"],
            "planner_use_start": request["use_start"] == (relation["planner_use_start"] == "true"),
        }
        for name, ok in checks.items():
            if not ok: fail(f"C1 relation/request mismatch {edge}: {name}")
        for label in ("start", "goal"):
            prefix = "requested_" + label + "_"
            for coord in ("x", "y", "yaw"):
                if not close(float(request[label][coord]), float(relation[prefix + coord])):
                    fail(f"endpoint mismatch {edge} {label}.{coord}")
        if not close(float(request["target_information_gain"]), float(relation["target_information_gain"])):
            fail(f"target gain mismatch {edge}")
        expected_heuristic = float(relation["heuristic_cost"])
        if not close(float(request["heuristic_cost"]), expected_heuristic): fail(f"heuristic mismatch {edge}")
        action = audit.get("action", {})
        status = action.get("status")
        query_validity = action.get("query_validity")
        if audit.get("status") != "PASS": fail(f"attempt audit is not PASS for {edge}")
        if audit.get("submission_count") != 1: fail(f"attempt submission count invalid for {edge}")
        if action.get("source") != "CONTROLLED_REFERENCE" or action.get("submission") != "SUBMITTED":
            fail(f"attempt source/submission contract failed for {edge}")
        if audit.get("baseline_before_submit", {}).get("equal") is not True: fail(f"H0 mismatch for {edge}")
        post = audit.get("post_query_costmap", {})
        if post.get("mutation_classification") not in ("NO_CHANGE", "EXPECTED_NAVFN_START_CLEAR"):
            fail(f"invalid Costmap mutation for {edge}")
        if len(post.get("changed_indices", [])) != post.get("changed_cell_count"):
            fail(f"Costmap diff count mismatch for {edge}")
        if post.get("mutation_classification") == "EXPECTED_NAVFN_START_CLEAR":
            if post.get("changed_cell_count") != 1 or post.get("changed_indices", [None])[0] != post.get("navfn_start_linear_index"):
                fail(f"NavFn start-clear evidence mismatch for {edge}")
            if post.get("baseline_start_cell_cost") == 0 or post.get("post_start_cell_cost") != 0:
                fail(f"NavFn start-clear value transition mismatch for {edge}")
        restore = audit.get("restore", {})
        if restore.get("first_equal_h0") is not True or restore.get("second_equal_h0") is not True:
            fail(f"restore evidence incomplete for {edge}")
        if status == "SUCCESS":
            if action.get("goal_accepted") is not True or action.get("action_terminal_confirmed") is not True or action.get("raw_action_terminal") != "SUCCEEDED":
                fail(f"successful Action lifecycle is not trusted for {edge}")
            if query_validity != "L2_QUERY_VALID": fail(f"successful edge lacks L2 validity {edge}")
            metrics = independent_path_cost(request, action, values)
            for field in ("path_polyline_length_m", "start_endpoint_deviation_m", "goal_endpoint_deviation_m", "refined_length_m", "reference_cost"):
                if not close(float(action[field]), metrics[field]): fail(f"saved {field} mismatch for {edge}")
            final_status = "SUCCESS"; cost = metrics["reference_cost"]
        else:
            if query_validity not in ("L2_BASELINE_VERIFIED", "REFERENCE_DATA_INVALID"):
                fail(f"invalid failed-edge query validity {edge}")
            final_status = status if status in STATUSES else "ACTION_FAILED"; cost = None
        attempt_id = f"c2-3-readonly-{edge[0]}-{edge[1]}-{sha_bytes(audit_path.read_bytes())[:16]}"
        edges.append({"schema_version": 1, "problem_id": problem.problem_id,
                      "reference_context_id": expected_context,
                      "source_node_id": edge[0], "target_node_id": edge[1], "relation_identity": rid,
                      "final_status": final_status, "l2_query_validity": query_validity,
                      "selected_attempt_id": attempt_id, "requested_start_x": relation["requested_start_x"],
                      "requested_start_y": relation["requested_start_y"], "requested_start_yaw": relation["requested_start_yaw"],
                      "requested_goal_x": relation["requested_goal_x"], "requested_goal_y": relation["requested_goal_y"],
                      "requested_goal_yaw": relation["requested_goal_yaw"], "frame_id": relation["frame_id"],
                      "planner_id": relation["planner_id"], "planner_use_start": relation["planner_use_start"],
                      "target_information_gain": relation["target_information_gain"], "heuristic_cost": relation["heuristic_cost"],
                      "path_point_count": metrics["path_point_count"] if status == "SUCCESS" else "",
                      "path_polyline_length_m": metrics["path_polyline_length_m"] if status == "SUCCESS" else "",
                      "start_endpoint_deviation_m": metrics["start_endpoint_deviation_m"] if status == "SUCCESS" else "",
                      "goal_endpoint_deviation_m": metrics["goal_endpoint_deviation_m"] if status == "SUCCESS" else "",
                      "refined_length_m": metrics["refined_length_m"] if status == "SUCCESS" else "",
                      "reference_cost": cost if cost is not None else "",
                      "attempt_audit_sha256": sha_bytes(audit_path.read_bytes()),
                      "path_evidence_sha256": canonical_id(action.get("raw_path")) if status == "SUCCESS" else "",
                      "failure_reason": "" if status == "SUCCESS" else action.get("reason", final_status)})
    inputs["problem"].assert_source_unchanged()
    return edges


CSV_FIELDS = [
    "schema_version", "problem_id", "reference_context_id", "source_node_id", "target_node_id",
    "relation_identity", "final_status", "l2_query_validity", "selected_attempt_id",
    "requested_start_x", "requested_start_y", "requested_start_yaw", "requested_goal_x",
    "requested_goal_y", "requested_goal_yaw", "frame_id", "planner_id", "planner_use_start",
    "target_information_gain", "heuristic_cost", "path_point_count", "path_polyline_length_m",
    "start_endpoint_deviation_m", "goal_endpoint_deviation_m", "refined_length_m", "reference_cost",
    "attempt_audit_sha256", "path_evidence_sha256", "failure_reason",
]


def matrix_identity(edges: list[dict[str, Any]], m: int, problem_id: str, context_id: str) -> tuple[str, dict[str, Any]]:
    relations = [{"source_node_id": row["source_node_id"], "target_node_id": row["target_node_id"],
                  "relation_identity": row["relation_identity"], "final_status": row["final_status"],
                  "l2_query_validity": row["l2_query_validity"],
                  "reference_cost": row["reference_cost"] if row["reference_cost"] != "" else None} for row in edges]
    identity = {"schema": "tag_ch2_reference_matrix_identity_v1", "matrix_schema_version": 1,
                "problem_id": problem_id, "reference_context_id": context_id, "node_count": m + 1,
                "legal_relation_count": m * m, "relations": relations}
    return canonical_id(identity), identity


def matrix_rows(edges: list[dict[str, Any]], m: int) -> tuple[list[list[Any]], list[list[Any]]]:
    lookup = {(r["source_node_id"], r["target_node_id"]): r for r in edges}
    values = [["node_id"] + list(range(m + 1))]
    statuses = [["node_id"] + list(range(m + 1))]
    for source in range(m + 1):
        value_row = [source]; status_row = [source]
        for target in range(m + 1):
            if source == target or target == 0:
                value_row.append(""); status_row.append("NOT_APPLICABLE")
            else:
                row = lookup[(source, target)]; status_row.append(row["final_status"])
                value_row.append(row["reference_cost"] if row["final_status"] == "SUCCESS" and row["l2_query_validity"] == "L2_QUERY_VALID" else "")
        values.append(value_row); statuses.append(status_row)
    return values, statuses


def write_csv(path: Path, rows: list[list[Any]], fields: list[str] | None = None) -> None:
    with path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        for row in rows: writer.writerow(row)
        stream.flush(); os.fsync(stream.fileno())


def write_edge_csv(path: Path, edges: list[dict[str, Any]]) -> None:
    with path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=CSV_FIELDS, lineterminator="\n")
        writer.writeheader()
        for row in edges: writer.writerow({field: row[field] for field in CSV_FIELDS})
        stream.flush(); os.fsync(stream.fileno())
