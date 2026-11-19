#!/usr/bin/env python3
"""Consume JSON emitted by the production C++ action serializer."""
from __future__ import annotations

import json
import copy
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "scripts" / "c3"))
from batch_attempt_contract import (ContractError, attempt_identity, build_attempt_manifest,
                                    evidence_json_bytes, sha_bytes, validate_attempt_contract)


def require(value: bool, message: str) -> None:
    if not value:
        raise RuntimeError(message)


def expect_fail(fn, reason: str, label: str) -> None:
    try:
        fn()
    except ContractError as error:
        require(reason in str(error), f"{label}: wrong failure: {error}")
    else:
        raise RuntimeError(f"{label}: unexpectedly accepted")


def synthetic_attempt(action: dict, status: str) -> tuple[dict, dict, dict]:
    plan = {
        "schema_version": 1, "schema": "tag_ch2_c3_batch_manifest_v1",
        "batch_id": "123e4567-e89b-42d3-a456-426614174088",
        "problem_id": "a" * 64, "reference_context_id": "b" * 64,
        "attempt_schema_version": 1, "node_count": 2, "legal_relation_count": 1,
        "ordered_relations": [{"relation_index": 0, "source_node_id": 0,
                               "target_node_id": 1, "relation_identity": "c" * 64,
                               "planned_sequence": 0}],
    }
    identity = attempt_identity(plan, 0, 0, 1, 1)
    shared = {
        "c3_attempt_binding_schema": "tag_ch2_c3_attempt_binding_v1",
        "batch_id": plan["batch_id"], "problem_id": plan["problem_id"],
        "reference_context_id": plan["reference_context_id"], "relation_index": 0,
        "source_node_id": 0, "target_node_id": 1, "relation_identity": "c" * 64,
        "attempt_sequence": 0, "attempt_id": identity["attempt_id"], "query_id": 1,
    }
    request = {**shared, "planner_id": "GridBased", "use_start": True}
    audit = {**shared, "action": action}
    manifest = build_attempt_manifest(
        plan, 0, 0, 1, request, audit, evidence_type="SYNTHETIC_TEST",
        failure_reason="" if status == "SUCCESS" else status)
    return manifest, request, audit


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
    for case in ("SUCCESS", "NO_VALID_PATH", "PLANNER_TIMEOUT", "CLIENT_TIMEOUT_LATE_SUCCESS"):
        status = by_case[case]["effective_query_status"]
        manifest, request, audit = synthetic_attempt(by_case[case], status)
        result = validate_attempt_contract(
            manifest, request, audit, evidence_json_bytes(request), evidence_json_bytes(audit))
        require(result["status"] == "PASS" and result["effective_query_status"] == status and
                result["formal_qualification"] == "NOT_GRANTED",
                f"{case} did not pass the formal Python attempt contract")
        print("PASS T12_formal_attempt_" + case)
    no_result = by_case["NO_OBSERVED_RESULT"]
    expect_fail(lambda: synthetic_attempt(no_result, no_result["effective_query_status"]),
                "Action terminal evidence is incomplete", "T12 unobserved terminal")

    success_manifest, success_request, success_audit = synthetic_attempt(by_case["SUCCESS"], "SUCCESS")
    wrong_code_audit = copy.deepcopy(success_audit)
    wrong_code_audit["action"]["observed_planner_error_code"] = 208
    expect_fail(lambda: validate_attempt_contract(
        {**success_manifest,
         "audit_sha256": sha_bytes(evidence_json_bytes(wrong_code_audit))},
        success_request, wrong_code_audit,
        evidence_json_bytes(success_request), evidence_json_bytes(wrong_code_audit)),
        "SUCCESS contradicts raw Action", "T12 altered SUCCESS error code")
    wrong_id_audit = copy.deepcopy(success_audit); wrong_id_audit["attempt_id"] = "f" * 64
    expect_fail(lambda: validate_attempt_contract(
        {**success_manifest, "audit_sha256": sha_bytes(evidence_json_bytes(wrong_id_audit))},
        success_request, wrong_id_audit,
        evidence_json_bytes(success_request), evidence_json_bytes(wrong_id_audit)),
        "audit attempt_id mismatch", "T12 altered audit attempt ID")
    print("PASS T12_reject_unobserved_and_tampered_evidence")
    print("PASS T12_cpp_production_json_consumed_by_formal_python_attempt_validator")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
