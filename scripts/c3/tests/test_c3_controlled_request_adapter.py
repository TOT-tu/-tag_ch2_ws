#!/usr/bin/env python3
"""Offline C3 request binding and historical C2 compatibility tests."""
from __future__ import annotations

import copy
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "c3"))
from batch_attempt_contract import ContractError, validate_batch_plan
from c3_controlled_request_adapter import adapt_controlled_request, validate_c3_bound_request


def require(value: bool, message: str) -> None:
    if not value:
        raise RuntimeError(message)


def expect_fail(fn, reason: str, label: str) -> None:
    try:
        fn()
    except (ContractError, ValueError) as error:
        require(reason in str(error), f"{label}: wrong failure: {error}")
    else:
        raise RuntimeError(f"{label}: unexpectedly accepted")


def main() -> int:
    plan = {
        "schema_version": 1, "schema": "tag_ch2_c3_batch_manifest_v1",
        "batch_id": "123e4567-e89b-42d3-a456-426614174099",
        "problem_id": "a" * 64, "reference_context_id": "b" * 64,
        "attempt_schema_version": 1, "node_count": 2, "legal_relation_count": 1,
        "ordered_relations": [{"relation_index": 7, "source_node_id": 0,
                               "target_node_id": 1, "relation_identity": "c" * 64,
                               "planned_sequence": 0}]}
    validate_batch_plan(plan)
    c2 = {
        "problem_id": plan["problem_id"], "reference_context_id": plan["reference_context_id"],
        "baseline_hash": "d" * 64, "baseline_frame_id": "map",
        "baseline_geometry": {"width": 2, "height": 2, "resolution": 1.0,
                              "origin_x": 0.0, "origin_y": 0.0},
        "planner_configuration_identity": "e" * 64,
        "relation_identity": "c" * 64, "source_node_id": 0, "target_node_id": 1,
        "start": {"x": 0.5, "y": 0.5, "yaw": 0.0, "frame_id": "map"},
        "goal": {"x": 1.5, "y": 1.5, "yaw": 0.0, "frame_id": "map"},
        "action_name": "/reference/compute_path_to_pose", "planner_id": "GridBased",
        "use_start": True, "target_information_gain": 3.5, "heuristic_cost": 2.0,
        "unified_cost": {"w_d": 1.0, "r_s": 2.0, "gamma": 0.5, "epsilon": 1e-9},
        # Historical C2 query IDs used a different formula; the adapter replaces it.
        "query_id": 2,
    }
    bound = adapt_controlled_request(plan, c2, 7)
    require(bound["c3_attempt_binding_schema"] == "tag_ch2_c3_attempt_binding_v1" and
            bound["batch_id"] == plan["batch_id"] and bound["attempt_sequence"] == 0 and
            bound["query_id"] == 1 and bound["source_node_id"] == 0 and
            bound["target_node_id"] == 1 and isinstance(bound["start"]["x"], float),
            "T9 complete C3 binding and ordinary JSON floats")
    require(validate_c3_bound_request(plan, bound) is bound, "T9 bound request validation")
    expect_fail(lambda: adapt_controlled_request(plan, {**c2, "batch_id": "x"}, 7),
                "partial or caller-supplied C3 binding", "T9 caller C3 override")
    for field in ("batch_id", "attempt_id", "attempt_sequence"):
        partial = copy.deepcopy(c2)
        partial[field] = plan["batch_id"] if field == "batch_id" else ("f" * 64 if field == "attempt_id" else 0)
        expect_fail(lambda partial=partial: adapt_controlled_request(plan, partial, 7),
                    "partial or caller-supplied C3 binding", f"T9 partial {field}")
    bad = copy.deepcopy(bound); bad["relation_identity"] = "f" * 64
    expect_fail(lambda: validate_c3_bound_request(plan, bad), "identity mismatch", "T9 relation mismatch")
    # T10: the adapter does not require C3 fields in a historical C2 request.
    require("c3_attempt_binding_schema" not in c2 and "batch_id" not in c2,
            "T10 historical request was mutated")
    print("PASS T9_c3_identity_binding")
    print("PASS T10_historical_c2_compatibility")
    print("PASS T11_ordinary_json_evidence_values")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
