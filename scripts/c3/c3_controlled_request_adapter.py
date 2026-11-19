"""C3-2.2-A adapter for binding a validated C2 controlled request to an attempt.

The adapter only copies and validates frozen C2 request data.  It does not
recompute a relation, risk, cost, or any Action result.
"""
from __future__ import annotations

import json
from typing import Any

from batch_attempt_contract import ContractError, attempt_identity, fail, validate_batch_plan


C3_BINDING_SCHEMA = "tag_ch2_c3_attempt_binding_v1"


def _same_type(left: Any, right: Any) -> bool:
    if type(left) is not type(right):
        return False
    if isinstance(left, dict):
        return left.keys() == right.keys() and all(_same_type(left[k], right[k]) for k in left)
    if isinstance(left, list):
        return len(left) == len(right) and all(_same_type(a, b) for a, b in zip(left, right))
    return left == right


def adapt_controlled_request(plan: dict[str, Any], c2_request: dict[str, Any],
                             relation_index: int) -> dict[str, Any]:
    """Return ordinary-JSON C3 request metadata bound before Action submission."""
    validate_batch_plan(plan)
    if not isinstance(c2_request, dict):
        fail("C2 controlled request must be an object")
    relation = next((item for item in plan["ordered_relations"]
                     if item["relation_index"] == relation_index), None)
    if relation is None:
        fail("relation_index is not in the validated C3 batch plan")
    c3_fields = ("c3_attempt_binding_schema", "batch_id", "relation_index",
                 "attempt_sequence", "attempt_id")
    supplied = [field for field in c3_fields if field in c2_request]
    if supplied:
        fail("C2 request must not contain partial or caller-supplied C3 binding")
    for field in ("problem_id", "reference_context_id", "relation_identity",
                  "source_node_id", "target_node_id"):
        if field not in c2_request:
            fail(f"C2 request missing frozen identity field: {field}")
    expected = {
        "problem_id": plan["problem_id"],
        "reference_context_id": plan["reference_context_id"],
        "relation_identity": relation["relation_identity"],
        "source_node_id": relation["source_node_id"],
        "target_node_id": relation["target_node_id"],
    }
    for field, value in expected.items():
        if c2_request[field] != value or type(c2_request[field]) is not type(value):
            fail(f"C2 request frozen identity mismatch: {field}")
    sequence = relation["planned_sequence"]
    identity = attempt_identity(plan, relation_index, sequence, 1, sequence + 1)
    output = json.loads(json.dumps(c2_request, ensure_ascii=False, allow_nan=False))
    output.update({
        "c3_attempt_binding_schema": C3_BINDING_SCHEMA,
        "batch_id": plan["batch_id"],
        "relation_index": relation_index,
        "attempt_sequence": sequence,
        "attempt_id": identity["attempt_id"],
        "query_id": sequence + 1,
    })
    return output


def validate_c3_bound_request(plan: dict[str, Any], request: dict[str, Any]) -> dict[str, Any]:
    """Validate the binding fields without changing ordinary C2 request values."""
    validate_batch_plan(plan)
    required = ("c3_attempt_binding_schema", "batch_id", "relation_index", "attempt_sequence", "attempt_id")
    if any(field not in request for field in required):
        fail("C3 request binding is incomplete")
    if request["c3_attempt_binding_schema"] != C3_BINDING_SCHEMA or request["batch_id"] != plan["batch_id"]:
        fail("C3 request binding schema or batch identity mismatch")
    relation_index = request["relation_index"]
    relation = next((item for item in plan["ordered_relations"]
                     if item["relation_index"] == relation_index), None)
    if relation is None or request["attempt_sequence"] != relation["planned_sequence"]:
        fail("C3 request sequence does not match planned relation")
    expected = attempt_identity(plan, relation_index, relation["planned_sequence"], 1,
                                relation["planned_sequence"] + 1)
    if request["attempt_id"] != expected["attempt_id"] or request.get("query_id") != relation["planned_sequence"] + 1:
        fail("C3 request attempt/query identity mismatch")
    for field in ("problem_id", "reference_context_id", "relation_identity", "source_node_id", "target_node_id"):
        if request.get(field) != (plan[field] if field in ("problem_id", "reference_context_id")
                                  else relation[field]):
            fail(f"C3 request identity mismatch: {field}")
    return request
