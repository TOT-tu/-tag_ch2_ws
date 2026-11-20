"""C3 real-execution identity proof schema, prepared without granting qualification."""
from __future__ import annotations

from pathlib import Path
import subprocess
from typing import Any

import batch_attempt_contract as contract
from c3_controlled_request_adapter import validate_c3_bound_request


SCHEMA = "c3_execution_proof_v1"
PREPARED_STATUS = "PREPARED_ONLY"
NOT_VERIFIED = "NOT_VERIFIED"
RUNTIME_CHECK_FIELDS = (
    "runtime_configuration_checked",
    "instance_ownership_checked",
    "context_implementation_matched",
)


def _hex(value: Any, lengths: tuple[int, ...], field: str) -> None:
    if (not isinstance(value, str) or len(value) not in lengths or
            any(character not in "0123456789abcdef" for character in value)):
        contract.fail(f"invalid {field}")


def _context_identity(context_dir: Path) -> tuple[dict, dict]:
    manifest = contract.strict_json(Path(context_dir) / "context_manifest.json")
    runtime = contract.strict_json(Path(context_dir) / "planner_runtime_configuration.json")
    return manifest, runtime


def _source_identity() -> dict[str, str]:
    c3_dir = Path(__file__).resolve().parent
    repository = c3_dir.parents[1]
    result = subprocess.run(
        ["git", "-C", str(repository), "rev-parse", "HEAD"],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, check=False)
    if result.returncode != 0:
        contract.fail("algorithm Git identity unavailable")
    return {
        "algorithm_git_sha": result.stdout.strip(),
        "coordinator_source_sha256": contract.sha_bytes(
            (c3_dir / "c3_batch_coordinator.py").read_bytes()),
        "runner_source_sha256": contract.sha_bytes(
            (c3_dir / "c3_real_controlled_runner.py").read_bytes()),
    }


def build_prepared_execution_proof(
        plan: dict, request_path: Path, audit_path: Path, problem_dir: Path,
        context_dir: Path, probe_path: Path, probe_returncode: int,
        runtime_checks: dict[str, bool]) -> dict:
    """Build a structural PREPARED_ONLY proof from actual evidence bytes and files."""
    request_bytes = Path(request_path).read_bytes()
    audit_bytes = Path(audit_path).read_bytes()
    request = contract.strict_json_bytes(request_bytes, "execution proof request")
    audit = contract.strict_json_bytes(audit_bytes, "execution proof audit")
    validate_c3_bound_request(plan, request, problem_dir, context_dir)
    manifest, runtime = _context_identity(context_dir)
    relation = next(item for item in plan["ordered_relations"]
                    if item["relation_index"] == request["relation_index"])
    for field in ("batch_id", "attempt_id", "relation_index", "relation_identity", "query_id",
                  "problem_id", "reference_context_id"):
        if audit.get(field) != request.get(field):
            contract.fail(f"audit/request identity mismatch: {field}")
    if type(probe_returncode) is not int:
        contract.fail("probe_returncode must be an integer")
    if set(runtime_checks) != set(RUNTIME_CHECK_FIELDS) or any(
            type(runtime_checks[field]) is not bool for field in RUNTIME_CHECK_FIELDS):
        contract.fail("runtime check fields are incomplete or invalid")
    probe_path = Path(probe_path)
    probe_sha = contract.sha_bytes(probe_path.read_bytes())
    if runtime["implementation"]["binaries"].get(probe_path.name) != probe_sha:
        contract.fail("probe implementation does not match controlled Context")
    source_identity = _source_identity()
    proof = {
        "schema": SCHEMA,
        "batch_id": request["batch_id"],
        "attempt_id": request["attempt_id"],
        "relation_index": request["relation_index"],
        "relation_identity": request["relation_identity"],
        "query_id": request["query_id"],
        "problem_id": request["problem_id"],
        "reference_context_id": request["reference_context_id"],
        "request_sha256": contract.sha_bytes(request_bytes),
        "audit_sha256": contract.sha_bytes(audit_bytes),
        **source_identity,
        "docker_image_id": runtime["implementation"]["image_id"],
        "planner_implementation_identity": runtime["implementation_identity"],
        "planner_configuration_identity": runtime["configuration_identity"],
        "probe_binary_sha256": probe_sha,
        "probe_returncode": probe_returncode,
        **runtime_checks,
        "execution_verification_status": PREPARED_STATUS,
        "formal_qualification": NOT_VERIFIED,
    }
    validate_execution_proof(
        proof, plan, request_bytes, audit_bytes, problem_dir, context_dir,
        probe_path, expected_runtime_checks=runtime_checks)
    if relation["relation_identity"] != proof["relation_identity"]:
        contract.fail("proof relation does not match plan")
    return proof


def validate_execution_proof(
        proof: dict, plan: dict, request_bytes: bytes, audit_bytes: bytes,
        problem_dir: Path, context_dir: Path, probe_path: Path,
        expected_runtime_checks: dict[str, bool]) -> dict:
    """Strictly validate a C1 proof; real qualification is intentionally closed."""
    if not isinstance(proof, dict) or proof.get("schema") != SCHEMA:
        contract.fail("execution proof schema mismatch")
    contract.validate_batch_plan(plan, problem_dir, context_dir)
    request = contract.strict_json_bytes(request_bytes, "execution proof request")
    audit = contract.strict_json_bytes(audit_bytes, "execution proof audit")
    validate_c3_bound_request(plan, request, problem_dir, context_dir)
    relation = next((item for item in plan["ordered_relations"]
                     if item["relation_index"] == request["relation_index"]), None)
    if relation is None:
        contract.fail("proof relation is not planned")
    expected_identity = contract.attempt_identity(
        plan, relation["relation_index"], relation["planned_sequence"], 1, request["query_id"])
    expected_identity_fields = {
        "batch_id": plan["batch_id"],
        "attempt_id": expected_identity["attempt_id"],
        "relation_index": relation["relation_index"],
        "relation_identity": relation["relation_identity"],
        "query_id": expected_identity["query_id"],
        "problem_id": plan["problem_id"],
        "reference_context_id": plan["reference_context_id"],
    }
    for field, value in expected_identity_fields.items():
        if proof.get(field) != value or request.get(field) != value:
            contract.fail(f"execution proof identity mismatch: {field}")
    for field in expected_identity_fields:
        if audit.get(field) != expected_identity_fields[field]:
            contract.fail(f"execution proof audit mismatch: {field}")
    if (proof.get("request_sha256") != contract.sha_bytes(request_bytes) or
            proof.get("audit_sha256") != contract.sha_bytes(audit_bytes)):
        contract.fail("execution proof evidence SHA mismatch")
    manifest, runtime = _context_identity(context_dir)
    source_identity = _source_identity()
    source_expectations = {
        **source_identity,
        "docker_image_id": runtime["implementation"]["image_id"],
        "planner_implementation_identity": runtime["implementation_identity"],
        "planner_configuration_identity": runtime["configuration_identity"],
        "probe_binary_sha256": contract.sha_bytes(Path(probe_path).read_bytes()),
    }
    if manifest["reference_context_id"] != plan["reference_context_id"]:
        contract.fail("execution proof Context identity mismatch")
    if runtime["implementation"]["binaries"].get(Path(probe_path).name) != source_expectations["probe_binary_sha256"]:
        contract.fail("execution proof probe implementation mismatch")
    for field, value in source_expectations.items():
        if proof.get(field) != value:
            contract.fail(f"execution proof source mismatch: {field}")
    _hex(proof["algorithm_git_sha"], (40, 64), "algorithm_git_sha")
    for field in ("request_sha256", "audit_sha256", "coordinator_source_sha256",
                  "runner_source_sha256", "planner_implementation_identity",
                  "planner_configuration_identity", "probe_binary_sha256"):
        _hex(proof.get(field), (64,), field)
    if type(proof.get("probe_returncode")) is not int:
        contract.fail("invalid probe_returncode")
    if set(expected_runtime_checks) != set(RUNTIME_CHECK_FIELDS):
        contract.fail("invalid expected runtime checks")
    for field in RUNTIME_CHECK_FIELDS:
        if type(proof.get(field)) is not bool or proof[field] is not expected_runtime_checks[field]:
            contract.fail(f"execution proof runtime check mismatch: {field}")
    if (proof.get("execution_verification_status") != PREPARED_STATUS or
            proof.get("formal_qualification") != NOT_VERIFIED):
        contract.fail("C1 execution proof cannot grant real qualification")
    return proof
