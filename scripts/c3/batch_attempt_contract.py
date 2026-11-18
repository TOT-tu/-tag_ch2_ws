"""Offline C3-2.1 batch/attempt contract and immutable storage.

This module deliberately has no ROS dependency and does not dispatch actions.
It uses the existing C1 canonical encoder and strict loader for identities.
"""
from __future__ import annotations

import csv
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import tempfile
import uuid
from typing import Any

sys_path = Path(__file__).resolve().parents[1]
import sys
sys.path.insert(0, str(sys_path / "c2"))
from c1_problem_reader import c1, plain, read_c1_problem
import reference_context


class ContractError(ValueError):
    pass


SCHEMA_VERSION = 1
ATTEMPT_SCHEMA = "tag_ch2_c3_attempt_identity_v1"
BATCH_SCHEMA = "tag_ch2_c3_batch_manifest_v1"
EVENTS = {
    "BATCH_CREATED", "QUERY_INTENT", "QUERY_SUBMISSION_OBSERVED",
    "ATTEMPT_COMMITTED", "BATCH_STOPPED", "BATCH_COMPLETED",
}
TERMINAL_RESULTS = {"SUCCESS", "NO_VALID_PATH", "TIMEOUT", "ACTION_FAILED", "CANCELED", "INVALID_RESULT"}
ATTEMPT_STATES = {"COMMITTED", "RECOVERY_REQUIRED", "BLOCKED"}
RELATION_STATES = {"NOT_QUERIED", "IN_FLIGHT", "COMMITTED", "BLOCKED", "RECOVERY_REQUIRED"}
HEX64 = re.compile(r"^[0-9a-f]{64}$")


def fail(message: str) -> None:
    raise ContractError(message)


def sha_bytes(value: bytes) -> str:
    return hashlib.sha256(value).hexdigest()


def strict_json(path: Path) -> Any:
    try:
        return c1.strict_json(path)
    except Exception as error:
        fail(f"invalid JSON {path}: {error}")


def write_json(path: Path, value: Any) -> None:
    payload = c1.encoded(c1.canonical(value)) + b"\n"
    path.write_bytes(payload)
    with path.open("rb") as stream:
        os.fsync(stream.fileno())


def fsync_dir(path: Path) -> None:
    fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def rename_noreplace(source: Path, target: Path) -> None:
    import ctypes
    import errno
    libc = ctypes.CDLL(None, use_errno=True)
    function = libc.renameat2
    function.argtypes = (ctypes.c_int, ctypes.c_char_p, ctypes.c_int, ctypes.c_char_p, ctypes.c_uint)
    function.restype = ctypes.c_int
    if function(-100, os.fsencode(source), -100, os.fsencode(target), 1) != 0:
        code = ctypes.get_errno()
        if code == errno.EEXIST:
            fail(f"immutable target already exists: {target}")
        raise OSError(code, os.strerror(code), str(target))


def _uuid4(value: str) -> None:
    try:
        parsed = uuid.UUID(value)
    except (ValueError, AttributeError) as error:
        fail(f"batch_id is not UUID: {value!r}")
    if parsed.version != 4 or str(parsed) != value.lower():
        fail(f"batch_id is not canonical UUIDv4: {value!r}")


def _hex(value: Any, field: str) -> None:
    if not isinstance(value, str) or not HEX64.fullmatch(value):
        fail(f"{field} must be lowercase SHA-256 hex")


def _read_context(context_dir: Path, problem_dir: Path) -> dict[str, Any]:
    problem = read_c1_problem(problem_dir)
    try:
        report = reference_context.validate_context(Path(context_dir).resolve(), problem.directory, controlled=True)
    except Exception as error:
        fail(f"C2 context validation failed: {error}")
    context_manifest = strict_json(Path(context_dir) / "context_manifest.json")
    return {"problem": problem, "context_report": report,
            "context_id": context_manifest["reference_context_id"]}


def create_batch_plan(problem_dir: Path, context_dir: Path, batch_id: str | None = None) -> dict[str, Any]:
    """Load a frozen C1 problem/C2 Context and produce a deterministic M² plan."""
    loaded = _read_context(Path(context_dir), Path(problem_dir))
    problem = loaded["problem"]
    if batch_id is None:
        batch_id = str(uuid.uuid4())
    _uuid4(batch_id)
    relations = [plain(value) for value in problem.loaded["relations"]]
    candidates = plain(problem.loaded["candidates"]["candidates"])
    m = len(candidates)
    expected = {(0, j) for j in range(1, m + 1)} | {
        (i, j) for i in range(1, m + 1) for j in range(1, m + 1) if i != j}
    indexed: dict[tuple[int, int], tuple[int, dict[str, Any]]] = {}
    for relation_index, relation in enumerate(relations):
        edge = (int(relation["source_node_id"]), int(relation["target_node_id"]))
        if edge in indexed or edge not in expected:
            fail(f"invalid or duplicate C1 relation: {edge}")
        indexed[edge] = (relation_index, relation)
    if set(indexed) != expected or len(relations) != m * m:
        fail("C1 M² directed relation coverage failed")
    ordered = []
    for planned_sequence, edge in enumerate(sorted(expected)):
        relation_index, relation = indexed[edge]
        ordered.append({
            "relation_index": relation_index,
            "source_node_id": edge[0], "target_node_id": edge[1],
            "relation_identity": sha_bytes(c1.encoded(relation)),
            "planned_sequence": planned_sequence,
        })
    return {
        "schema_version": SCHEMA_VERSION, "schema": BATCH_SCHEMA,
        "batch_id": batch_id, "problem_id": problem.problem_id,
        "reference_context_id": loaded["context_id"],
        "attempt_schema_version": SCHEMA_VERSION,
        "node_count": m + 1, "legal_relation_count": m * m,
        "ordered_relations": ordered,
    }


def validate_batch_plan(plan: dict[str, Any], problem_dir: Path | None = None,
                        context_dir: Path | None = None) -> dict[str, Any]:
    if not isinstance(plan, dict) or plan.get("schema_version") != SCHEMA_VERSION or plan.get("schema") != BATCH_SCHEMA:
        fail("invalid batch plan schema")
    _uuid4(plan.get("batch_id", "")); _hex(plan.get("problem_id"), "problem_id"); _hex(plan.get("reference_context_id"), "reference_context_id")
    if plan.get("attempt_schema_version") != SCHEMA_VERSION or type(plan.get("node_count")) is not int:
        fail("invalid batch identity fields")
    m = plan["node_count"] - 1
    expected = sorted({(0, j) for j in range(1, m + 1)} | {
        (i, j) for i in range(1, m + 1) for j in range(1, m + 1) if i != j})
    ordered = plan.get("ordered_relations")
    if plan.get("legal_relation_count") != m * m or not isinstance(ordered, list) or len(ordered) != m * m:
        fail("batch M² count mismatch")
    if [(x.get("source_node_id"), x.get("target_node_id")) for x in ordered] != expected:
        fail("batch relation order or coverage mismatch")
    if [x.get("planned_sequence") for x in ordered] != list(range(m * m)):
        fail("planned_sequence is not contiguous")
    indexes = [x.get("relation_index") for x in ordered]
    if len(set(indexes)) != m * m or any(type(index) is not int or index < 0 for index in indexes):
        fail("C1 relation_index is not unique and non-negative")
    for item in ordered:
        _hex(item.get("relation_identity"), "relation_identity")
    if problem_dir is not None and context_dir is not None:
        expected_plan = create_batch_plan(problem_dir, context_dir, plan["batch_id"])
        if expected_plan != plan:
            fail("batch plan does not match strict C1/C2 source identities")
    return {"status": "PASS", "batch_id": plan["batch_id"], "relation_count": len(ordered),
            "ordered_relations": ordered}


def _relation(plan: dict[str, Any], relation_index: int) -> dict[str, Any]:
    matches = [item for item in plan["ordered_relations"] if item["relation_index"] == relation_index]
    if len(matches) != 1:
        fail(f"unknown or ambiguous relation_index: {relation_index}")
    return matches[0]


def attempt_identity(plan: dict[str, Any], relation_index: int, attempt_sequence: int,
                     attempt_number: int = 1, query_id: int | None = None) -> dict[str, Any]:
    validate_batch_plan(plan)
    relation = _relation(plan, relation_index)
    if type(attempt_sequence) is not int or attempt_sequence < 0:
        fail("attempt_sequence must be a non-negative integer")
    if attempt_number != 1:
        fail("automatic retry is not supported in C3-2.1")
    if query_id is None:
        query_id = attempt_sequence + 1
    if type(query_id) is not int or query_id <= 0:
        fail("query_id must be a positive integer")
    identity = {"schema": ATTEMPT_SCHEMA, "batch_id": plan["batch_id"],
                "relation_identity": relation["relation_identity"],
                "attempt_sequence": attempt_sequence}
    return {"schema": ATTEMPT_SCHEMA, "schema_version": SCHEMA_VERSION,
            "batch_id": plan["batch_id"], "problem_id": plan["problem_id"],
            "reference_context_id": plan["reference_context_id"],
            "relation_index": relation_index,
            "source_node_id": relation["source_node_id"], "target_node_id": relation["target_node_id"],
            "relation_identity": relation["relation_identity"],
            "attempt_sequence": attempt_sequence, "attempt_number": attempt_number,
            "attempt_id": sha_bytes(c1.encoded(c1.canonical(identity))),
            "query_id": query_id}


def _action_contract(audit: dict[str, Any]) -> dict[str, Any]:
    action = audit.get("action")
    if not isinstance(action, dict): fail("attempt audit action contract is missing")
    required = ("observed_action_terminal", "observed_planner_error_code", "timeout_locked",
                "effective_query_status", "goal_sent", "goal_accepted", "action_terminal_confirmed",
                "cleanup_status", "cancel_requested", "cancel_response_received", "cancel_response_accepted")
    missing = [key for key in required if key not in action]
    if missing: fail(f"attempt action contract missing fields: {', '.join(missing)}")
    return action


def validate_attempt_contract(manifest: dict[str, Any], request: dict[str, Any], audit: dict[str, Any],
                             request_bytes: bytes | None = None, audit_bytes: bytes | None = None) -> dict[str, Any]:
    """Validate state separation; this never computes a reference path cost."""
    required = ("schema_version", "schema", "batch_id", "problem_id", "reference_context_id",
                "relation_index", "source_node_id", "target_node_id", "relation_identity",
                "attempt_sequence", "attempt_number", "attempt_id", "query_id",
                "request_reference", "request_sha256", "audit_reference", "audit_sha256",
                "evidence_type", "attempt_status", "failure_reason")
    if any(key not in manifest for key in required): fail("attempt manifest missing required field")
    if manifest["schema"] != ATTEMPT_SCHEMA or manifest["schema_version"] != SCHEMA_VERSION:
        fail("attempt schema mismatch")
    _uuid4(manifest["batch_id"]); _hex(manifest["problem_id"], "problem_id"); _hex(manifest["reference_context_id"], "reference_context_id")
    _hex(manifest["relation_identity"], "relation_identity"); _hex(manifest["attempt_id"], "attempt_id")
    if manifest["attempt_number"] != 1 or type(manifest["attempt_sequence"]) is not int or manifest["attempt_sequence"] < 0:
        fail("invalid attempt sequence/number")
    if type(manifest["query_id"]) is not int or manifest["query_id"] <= 0:
        fail("invalid attempt query_id")
    if manifest["attempt_status"] not in ATTEMPT_STATES:
        fail("invalid attempt_status")
    if manifest["evidence_type"] not in ("SYNTHETIC_TEST", "REAL_ROS_VERIFIED"):
        fail("unsupported evidence_type")
    if request_bytes is not None and sha_bytes(request_bytes) != manifest["request_sha256"]:
        fail("request SHA-256 mismatch")
    if audit_bytes is not None and sha_bytes(audit_bytes) != manifest["audit_sha256"]:
        fail("audit SHA-256 mismatch")
    for field in ("batch_id", "problem_id", "reference_context_id"):
        if request.get(field) != manifest[field] or audit.get(field) != manifest[field]:
            fail(f"attempt {field} mismatch")
    for field in ("relation_index", "source_node_id", "target_node_id", "query_id", "relation_identity"):
        if request.get(field) != manifest[field] or audit.get(field) != manifest[field]:
            fail(f"attempt {field} mismatch")
    action = _action_contract(audit)
    status = action["effective_query_status"]
    terminal = action["observed_action_terminal"]
    code = action["observed_planner_error_code"]
    cleanup = action["cleanup_status"]
    if type(action["timeout_locked"]) is not bool or type(action["goal_sent"]) is not bool or type(action["goal_accepted"]) is not bool or type(action["action_terminal_confirmed"]) is not bool:
        fail("attempt action boolean field has invalid type")
    if type(code) is not int or type(cleanup) is not int or cleanup not in range(5):
        fail("attempt action enum field has invalid type/value")
    if not action["goal_sent"] or not action["goal_accepted"] or not action["action_terminal_confirmed"]:
        fail("attempt Action terminal evidence is incomplete")
    if cleanup in (1, 2, 4): fail(f"attempt cleanup is not confirmed: {cleanup}")
    if status == "SUCCESS":
        if action["timeout_locked"] or terminal != "SUCCEEDED" or code != 0 or cleanup != 0:
            fail("SUCCESS contradicts raw Action, timeout lock, or cleanup")
    elif status == "NO_VALID_PATH":
        if action["timeout_locked"] or terminal != "ABORTED" or code != 208:
            fail("NO_VALID_PATH contradicts raw Action or timeout lock")
    elif status == "TIMEOUT":
        if not action["timeout_locked"]:
            fail("TIMEOUT is missing timeout lock")
        if cleanup == 3 and terminal not in ("SUCCEEDED", "CANCELED", "ABORTED", "TIMEOUT"):
            fail("confirmed timeout cleanup lacks terminal evidence")
    elif status == "CANCELED":
        if action["timeout_locked"] or terminal != "CANCELED": fail("CANCELED contradicts raw Action")
    elif status not in ("ACTION_FAILED", "INVALID_RESULT"):
        fail(f"unsupported effective query status: {status}")
    if manifest["attempt_status"] == "COMMITTED" and status in TERMINAL_RESULTS and not manifest["failure_reason"] and status != "SUCCESS":
        fail("failed committed attempt lacks failure_reason")
    return {"status": "PASS", "attempt_id": manifest["attempt_id"],
            "effective_query_status": status, "evidence_type": manifest["evidence_type"],
            "formal_qualification": "NOT_GRANTED" if manifest["evidence_type"] == "SYNTHETIC_TEST" else "SOURCE_BOUND"}


def build_attempt_manifest(plan: dict[str, Any], relation_index: int, attempt_sequence: int,
                           query_id: int, request: dict[str, Any], audit: dict[str, Any],
                           request_reference: str = "controlled_request.json",
                           audit_reference: str = "controlled_query_audit.json",
                           evidence_type: str = "SYNTHETIC_TEST", attempt_status: str = "COMMITTED",
                           failure_reason: str = "") -> dict[str, Any]:
    identity = attempt_identity(plan, relation_index, attempt_sequence, 1, query_id)
    request_bytes = c1.encoded(c1.canonical(request)) + b"\n"
    audit_bytes = c1.encoded(c1.canonical(audit)) + b"\n"
    manifest = {**identity, "request_reference": request_reference, "request_sha256": sha_bytes(request_bytes),
                "audit_reference": audit_reference, "audit_sha256": sha_bytes(audit_bytes),
                "evidence_type": evidence_type, "attempt_status": attempt_status,
                "failure_reason": failure_reason}
    validate_attempt_contract(manifest, request, audit, request_bytes, audit_bytes)
    return manifest


def _batch_manifest_path(batch_dir: Path) -> Path:
    return batch_dir / "batch_manifest.json"


def publish_batch(plan: dict[str, Any], parent: Path) -> Path:
    validate_batch_plan(plan)
    parent = Path(parent).resolve(); parent.mkdir(parents=True, exist_ok=True)
    target = parent / f"batch_{plan['batch_id']}"
    stage = Path(tempfile.mkdtemp(prefix=f".batch_{plan['batch_id']}.", dir=parent))
    try:
        write_json(stage / "batch_manifest.json", plan)
        (stage / "attempts").mkdir()
        ledger = stage / "batch_ledger.jsonl"
        event = {"event_sequence": 0, "batch_id": plan["batch_id"], "event_type": "BATCH_CREATED"}
        ledger.write_bytes(c1.encoded(c1.canonical(event)) + b"\n")
        with ledger.open("rb") as stream: os.fsync(stream.fileno())
        fsync_dir(stage / "attempts"); fsync_dir(stage)
        rename_noreplace(stage, target); fsync_dir(parent)
        validate_batch(target)
        return target
    finally:
        if stage.exists(): shutil.rmtree(stage)


def _load_events(batch_dir: Path) -> list[dict[str, Any]]:
    path = batch_dir / "batch_ledger.jsonl"
    if not path.is_file() or path.is_symlink(): fail("batch ledger is missing or unsafe")
    events = []
    for line_number, line in enumerate(path.read_bytes().splitlines(), 1):
        try:
            event = json.loads(line.decode("utf-8"), parse_constant=lambda value: (_ for _ in ()).throw(ValueError(value)))
        except Exception as error: fail(f"invalid ledger record {line_number}: {error}")
        if not isinstance(event, dict): fail(f"ledger record {line_number} is not an object")
        events.append(event)
    return events


def append_event(batch_dir: Path, event_type: str, attempt_id: str | None = None,
                 relation_identity: str | None = None) -> dict[str, Any]:
    batch_dir = Path(batch_dir).resolve(); plan = strict_json(batch_dir / "batch_manifest.json")
    validate_batch_plan(plan)
    if event_type not in EVENTS or event_type == "BATCH_CREATED": fail("invalid appended batch event")
    events = _load_events(batch_dir)
    state = replay_events(plan, events)
    if event_type == "QUERY_INTENT":
        if (not isinstance(relation_identity, str) or
                relation_identity not in {x["relation_identity"] for x in plan["ordered_relations"]} or
                not attempt_id):
            fail("QUERY_INTENT has unknown relation_identity or attempt_id")
        if state["by_relation"].get(relation_identity) != "NOT_QUERIED": fail("duplicate or late QUERY_INTENT")
        if attempt_id in state["by_attempt"]: fail("duplicate QUERY_INTENT attempt_id")
    if event_type == "QUERY_SUBMISSION_OBSERVED":
        if state["by_attempt"].get(attempt_id) != "IN_FLIGHT": fail("submission observed without QUERY_INTENT")
    if event_type == "ATTEMPT_COMMITTED":
        if not attempt_id or not relation_identity or state["by_relation"].get(relation_identity) != "IN_FLIGHT":
            fail("attempt committed without in-flight relation")
        if not (batch_dir / "attempts" / attempt_id / "attempt_manifest.json").is_file():
            fail("attempt committed event references missing attempt")
    if event_type == "BATCH_COMPLETED" and state["recovery_required"]:
        fail("cannot complete batch while recovery is required")
    if event_type == "BATCH_COMPLETED" and not state["stopped"]:
        fail("BATCH_COMPLETED requires BATCH_STOPPED")
    if event_type == "BATCH_STOPPED" and state["stopped"]: fail("duplicate BATCH_STOPPED")
    if event_type == "BATCH_COMPLETED" and state["completed"]: fail("duplicate BATCH_COMPLETED")
    event = {"event_sequence": len(events), "batch_id": plan["batch_id"], "event_type": event_type}
    if attempt_id is not None: event["attempt_id"] = attempt_id
    if relation_identity is not None: event["relation_identity"] = relation_identity
    with (batch_dir / "batch_ledger.jsonl").open("ab") as stream:
        stream.write(c1.encoded(c1.canonical(event)) + b"\n"); stream.flush(); os.fsync(stream.fileno())
    fsync_dir(batch_dir)
    return event


def publish_attempt(batch_dir: Path, manifest: dict[str, Any], request: dict[str, Any], audit: dict[str, Any]) -> Path:
    batch_dir = Path(batch_dir).resolve(); plan = strict_json(batch_dir / "batch_manifest.json"); validate_batch_plan(plan)
    if manifest["batch_id"] != plan["batch_id"]: fail("attempt batch identity mismatch")
    relation = _relation(plan, manifest["relation_index"])
    expected_identity = attempt_identity(plan, manifest["relation_index"], manifest["attempt_sequence"],
                                         manifest["attempt_number"], manifest["query_id"])
    if (manifest["relation_identity"] != relation["relation_identity"] or
            manifest["source_node_id"] != relation["source_node_id"] or
            manifest["target_node_id"] != relation["target_node_id"] or
            manifest["attempt_id"] != expected_identity["attempt_id"]):
        fail("attempt manifest does not match batch relation identity")
    request_bytes = c1.encoded(c1.canonical(request)) + b"\n"; audit_bytes = c1.encoded(c1.canonical(audit)) + b"\n"
    validate_attempt_contract(manifest, request, audit, request_bytes, audit_bytes)
    target = batch_dir / "attempts" / manifest["attempt_id"]
    stage = Path(tempfile.mkdtemp(prefix=f".{manifest['attempt_id']}.", dir=batch_dir / "attempts"))
    try:
        write_json(stage / "attempt_manifest.json", manifest)
        (stage / "controlled_request.json").write_bytes(request_bytes)
        with (stage / "controlled_request.json").open("rb") as stream: os.fsync(stream.fileno())
        (stage / "controlled_query_audit.json").write_bytes(audit_bytes)
        with (stage / "controlled_query_audit.json").open("rb") as stream: os.fsync(stream.fileno())
        fsync_dir(stage); rename_noreplace(stage, target); fsync_dir(batch_dir / "attempts")
        append_event(batch_dir, "ATTEMPT_COMMITTED", manifest["attempt_id"], manifest["relation_identity"])
        return target
    finally:
        if stage.exists(): shutil.rmtree(stage)


def replay_events(plan: dict[str, Any], events: list[dict[str, Any]]) -> dict[str, Any]:
    validate_batch_plan(plan)
    if not events or events[0].get("event_type") != "BATCH_CREATED": fail("ledger must begin with BATCH_CREATED")
    states = {item["relation_identity"]: "NOT_QUERIED" for item in plan["ordered_relations"]}
    by_attempt: dict[str, str] = {}; attempt_relations: dict[str, str] = {}
    seen_attempts: set[str] = set(); stopped = completed = False; recovery = False
    for expected_sequence, event in enumerate(events):
        if event.get("event_sequence") != expected_sequence or event.get("batch_id") != plan["batch_id"]:
            fail("ledger event sequence or batch identity mismatch")
        event_type = event.get("event_type")
        if event_type not in EVENTS: fail(f"unknown ledger event type: {event_type}")
        if expected_sequence == 0: continue
        relation = event.get("relation_identity"); attempt = event.get("attempt_id")
        if event_type == "QUERY_INTENT":
            if relation not in states or states[relation] != "NOT_QUERIED" or not attempt or attempt in by_attempt:
                fail("duplicate or invalid QUERY_INTENT")
            states[relation] = "IN_FLIGHT"
            by_attempt[attempt] = "IN_FLIGHT"
            attempt_relations[attempt] = relation
        elif event_type == "QUERY_SUBMISSION_OBSERVED":
            if not attempt or by_attempt.get(attempt) != "IN_FLIGHT": fail("invalid QUERY_SUBMISSION_OBSERVED")
        elif event_type == "ATTEMPT_COMMITTED":
            if (not attempt or not relation or states.get(relation) != "IN_FLIGHT" or
                    by_attempt.get(attempt) != "IN_FLIGHT" or attempt_relations.get(attempt) != relation or
                    attempt in seen_attempts):
                fail("invalid or duplicate ATTEMPT_COMMITTED")
            states[relation] = "COMMITTED"; by_attempt[attempt] = "COMMITTED"; seen_attempts.add(attempt)
        elif event_type == "BATCH_STOPPED":
            if stopped or relation is not None or attempt is not None: fail("invalid BATCH_STOPPED")
            stopped = True
            for identity, value in states.items():
                if value == "IN_FLIGHT": states[identity] = "RECOVERY_REQUIRED"; recovery = True
                elif value == "NOT_QUERIED": states[identity] = "NOT_QUERIED"
        elif event_type == "BATCH_COMPLETED":
            if completed or not stopped or relation is not None or attempt is not None or recovery: fail("invalid BATCH_COMPLETED")
            completed = True
    recovery = recovery or any(value == "IN_FLIGHT" for value in states.values())
    return {"by_relation": states, "by_attempt": by_attempt, "attempt_relations": attempt_relations, "stopped": stopped,
            "completed": completed, "recovery_required": recovery}


def validate_batch(batch_dir: Path) -> dict[str, Any]:
    batch_dir = Path(batch_dir).resolve()
    if not batch_dir.is_dir() or batch_dir.is_symlink(): fail("batch directory is missing or unsafe")
    plan = strict_json(batch_dir / "batch_manifest.json"); validate_batch_plan(plan)
    events = _load_events(batch_dir); state = replay_events(plan, events)
    attempts_dir = batch_dir / "attempts"
    if not attempts_dir.is_dir() or attempts_dir.is_symlink(): fail("attempts directory is missing or unsafe")
    committed_dirs = {path.name for path in attempts_dir.iterdir() if path.is_dir() and not path.is_symlink()}
    committed_ids = {attempt_id for attempt_id, value in state["by_attempt"].items() if value == "COMMITTED"}
    if committed_dirs != committed_ids: fail("attempt directories do not match committed ledger events")
    query_ids: set[int] = set(); sequences: set[int] = set()
    for attempt_id in committed_ids:
        manifest = strict_json(attempts_dir / attempt_id / "attempt_manifest.json")
        request_path = attempts_dir / attempt_id / "controlled_request.json"; audit_path = attempts_dir / attempt_id / "controlled_query_audit.json"
        request_bytes = request_path.read_bytes(); audit_bytes = audit_path.read_bytes()
        validate_attempt_contract(manifest, strict_json(request_path), strict_json(audit_path), request_bytes, audit_bytes)
        expected_identity = attempt_identity(plan, manifest["relation_index"], manifest["attempt_sequence"],
                                             manifest["attempt_number"], manifest["query_id"])
        relation = _relation(plan, manifest["relation_index"])
        if (manifest.get("attempt_id") != attempt_id or manifest.get("attempt_id") != expected_identity["attempt_id"] or
                manifest.get("relation_identity") != relation["relation_identity"]):
            fail("attempt directory/name identity mismatch")
        if manifest["query_id"] in query_ids: fail("duplicate query_id in batch attempts")
        if manifest["attempt_sequence"] in sequences: fail("duplicate attempt_sequence in batch attempts")
        query_ids.add(manifest["query_id"]); sequences.add(manifest["attempt_sequence"])
    return {"status": "PASS", "batch_id": plan["batch_id"], "relation_states": state["by_relation"],
            "recovery_required": state["recovery_required"], "completed": state["completed"],
            "committed_attempt_count": len(committed_ids)}
