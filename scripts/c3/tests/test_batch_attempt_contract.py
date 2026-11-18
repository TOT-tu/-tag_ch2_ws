#!/usr/bin/env python3
"""C3-2.1 offline T1-T10 contract and immutable-storage tests."""
from __future__ import annotations

import json
import multiprocessing
from pathlib import Path
import shutil
import tempfile

import sys
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "c3"))
from batch_attempt_contract import (ContractError, append_event, attempt_identity,
    build_attempt_manifest, create_batch_plan, publish_attempt, publish_batch,
    validate_attempt_contract, validate_batch, validate_batch_plan)
from c1_problem_reader import c1


def require(condition: bool, message: str) -> None:
    if not condition:
        raise RuntimeError(message)


def expect_fail(fn, reason: str, label: str) -> None:
    try:
        fn()
    except (ContractError, ValueError, OSError) as error:
        require(reason in str(error), f"{label}: wrong failure {error}")
    else:
        raise RuntimeError(f"{label}: unexpectedly accepted")


def request_for(plan: dict, relation: dict, query_id: int) -> dict:
    return {"batch_id": plan["batch_id"], "problem_id": plan["problem_id"],
            "reference_context_id": plan["reference_context_id"],
            "relation_index": relation["relation_index"],
            "source_node_id": relation["source_node_id"], "target_node_id": relation["target_node_id"],
            "relation_identity": relation["relation_identity"], "query_id": query_id,
            "planner_id": "GridBased", "use_start": True}


def audit_for(plan: dict, relation: dict, query_id: int, status: str = "SUCCESS",
              terminal: str = "SUCCEEDED", code: int = 0, timeout_locked: bool = False,
              cleanup: int = 0) -> dict:
    return {"batch_id": plan["batch_id"], "problem_id": plan["problem_id"],
            "reference_context_id": plan["reference_context_id"],
            "relation_index": relation["relation_index"],
            "source_node_id": relation["source_node_id"], "target_node_id": relation["target_node_id"],
            "relation_identity": relation["relation_identity"], "query_id": query_id,
            "query_validity": "L2_QUERY_VALID" if status == "SUCCESS" else "L2_BASELINE_VERIFIED",
            "baseline_before": {"equal": True}, "post_query_costmap": {"mutation_classification": "NO_CHANGE"},
            "restore": {"first_equal_h0": True, "second_equal_h0": True},
            "action": {"observed_action_terminal": terminal, "observed_planner_error_code": code,
                       "timeout_locked": timeout_locked, "effective_query_status": status,
                       "goal_sent": True, "goal_accepted": True, "action_terminal_confirmed": True,
                       "cleanup_status": cleanup, "cancel_requested": cleanup == 3,
                       "cancel_response_received": cleanup == 3,
                       "cancel_response_accepted": cleanup == 3}}


def make_attempt(plan: dict, sequence: int, status: str = "SUCCESS", terminal: str = "SUCCEEDED",
                 code: int = 0, timeout_locked: bool = False, cleanup: int = 0,
                 query_id: int | None = None) -> tuple[dict, dict, dict]:
    relation = plan["ordered_relations"][sequence]
    if query_id is None:
        query_id = sequence + 1
    request = request_for(plan, relation, query_id)
    audit = audit_for(plan, relation, query_id, status, terminal, code, timeout_locked, cleanup)
    manifest = build_attempt_manifest(plan, relation["relation_index"], sequence, query_id,
                                      request, audit, evidence_type="SYNTHETIC_TEST",
                                      failure_reason="" if status == "SUCCESS" else status)
    return manifest, request, audit


def race_worker(plan: dict, parent: str, queue) -> None:
    try:
        publish_batch(plan, Path(parent)); queue.put(0)
    except Exception:
        queue.put(1)


def attempt_race_worker(batch: str, manifest: dict, request: dict, audit: dict, queue) -> None:
    try:
        publish_attempt(Path(batch), manifest, request, audit); queue.put(0)
    except Exception:
        queue.put(1)


def main() -> int:
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument("--problem", type=Path, required=True)
    parser.add_argument("--context", type=Path, required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="tag_ch2_c3_2_1_") as temporary:
        root = Path(temporary)
        plan = create_batch_plan(args.problem, args.context, "123e4567-e89b-42d3-a456-426614174000")
        baseline = validate_batch_plan(plan, args.problem, args.context)
        require(baseline["relation_count"] == 4, "T1 M² relation count")
        edges = [(x["source_node_id"], x["target_node_id"]) for x in plan["ordered_relations"]]
        require(edges == sorted(edges) and (0, 1) in edges and (1, 0) not in edges, "T1 relation order/forward domain")
        require(len({x["relation_identity"] for x in plan["ordered_relations"]}) == 4, "T1 relation identities")
        # T2/T3: identities are deterministic, positive query IDs are unique, duplicate content is rejected.
        identities = [attempt_identity(plan, x["relation_index"], i) for i, x in enumerate(plan["ordered_relations"])]
        require(len({x["attempt_id"] for x in identities}) == 4 and len({x["query_id"] for x in identities}) == 4, "T2 identity uniqueness")
        batch = publish_batch(plan, root)
        manifest, request, audit = make_attempt(plan, 0)
        append_event(batch, "QUERY_INTENT", manifest["attempt_id"], manifest["relation_identity"])
        append_event(batch, "QUERY_SUBMISSION_OBSERVED", manifest["attempt_id"])
        publish_attempt(batch, manifest, request, audit)
        valid = validate_batch(batch)
        require(valid["committed_attempt_count"] == 1 and valid["relation_states"][manifest["relation_identity"]] == "COMMITTED", "T2 committed attempt")
        expect_fail(lambda: append_event(batch, "QUERY_INTENT", manifest["attempt_id"], manifest["relation_identity"]), "duplicate or late QUERY_INTENT", "T3 duplicate relation/attempt")
        duplicate_query = make_attempt(plan, 1, query_id=1)
        append_event(batch, "QUERY_INTENT", duplicate_query[0]["attempt_id"], duplicate_query[0]["relation_identity"])
        append_event(batch, "QUERY_SUBMISSION_OBSERVED", duplicate_query[0]["attempt_id"])
        publish_attempt(batch, duplicate_query[0], duplicate_query[1], duplicate_query[2])
        expect_fail(lambda: validate_batch(batch), "duplicate query_id in batch attempts", "T3 duplicate query_id")
        # T4: request/audit identity and SHA binding.
        request_bytes = c1.encoded(c1.canonical(request)) + b"\n"
        audit_bytes = c1.encoded(c1.canonical(audit)) + b"\n"
        expect_fail(lambda: validate_attempt_contract({**manifest, "request_sha256": "0" * 64}, request, audit, request_bytes, audit_bytes), "request SHA-256 mismatch", "T4 request hash")
        bad_audit = dict(audit); bad_audit["query_id"] = 999
        expect_fail(lambda: validate_attempt_contract(manifest, request, bad_audit), "attempt query_id mismatch", "T4 query identity")

        # T5: legal synthetic SUCCESS and NO_VALID_PATH contracts.
        no_path_manifest, no_path_request, no_path_audit = make_attempt(plan, 1, "NO_VALID_PATH", "ABORTED", 208)
        require(validate_attempt_contract(no_path_manifest, no_path_request, no_path_audit)["status"] == "PASS", "T5 NO_VALID_PATH")
        # T6: timeout lock wins over a late successful Action result.
        timeout_manifest, timeout_request, timeout_audit = make_attempt(plan, 2, "TIMEOUT", "SUCCEEDED", 0, True, 3)
        timeout_result = validate_attempt_contract(timeout_manifest, timeout_request, timeout_audit)
        require(timeout_result["effective_query_status"] == "TIMEOUT", "T6 timeout lock was downgraded")
        expect_fail(lambda: validate_attempt_contract({**timeout_manifest}, timeout_request,
            {**timeout_audit, "action": {**timeout_audit["action"], "effective_query_status": "SUCCESS"}}),
            "SUCCESS contradicts raw Action", "T6 timeout forged success")

        # T7: incomplete cleanup and missing terminal confirmation are never committed as trusted.
        for cleanup in (1, 2, 4):
            good = make_attempt(plan, 3)
            bad = (good[0], good[1], {**good[2], "action": {**good[2]["action"], "cleanup_status": cleanup}})
            expect_fail(lambda bad=bad: validate_attempt_contract(*bad), "attempt cleanup is not confirmed", f"T7 cleanup {cleanup}")
        unconfirmed = make_attempt(plan, 3)
        unconfirmed[2]["action"]["action_terminal_confirmed"] = False
        expect_fail(lambda: validate_attempt_contract(*unconfirmed), "Action terminal evidence is incomplete", "T7 terminal confirmation")

        # T8: no-overwrite and concurrent batch publication.
        expect_fail(lambda: publish_batch(plan, root), "immutable target already exists", "T8 existing batch")
        race_root = root / "race"; race_root.mkdir(); queue = multiprocessing.Queue()
        p1 = multiprocessing.Process(target=race_worker, args=(plan, str(race_root), queue)); p2 = multiprocessing.Process(target=race_worker, args=(plan, str(race_root), queue))
        p1.start(); p2.start(); p1.join(); p2.join(); results = sorted([queue.get(), queue.get()])
        require(results == [0, 1], f"T8 concurrent publication results: {results}")
        require(validate_batch(race_root / f"batch_{plan['batch_id']}")["status"] == "PASS", "T8 winner invalid")
        attempt_batch = publish_batch(create_batch_plan(args.problem, args.context, "123e4567-e89b-42d3-a456-426614174002"), root)
        am, ar, aa = make_attempt(create_batch_plan(args.problem, args.context, "123e4567-e89b-42d3-a456-426614174002"), 0)
        append_event(attempt_batch, "QUERY_INTENT", am["attempt_id"], am["relation_identity"])
        append_event(attempt_batch, "QUERY_SUBMISSION_OBSERVED", am["attempt_id"])
        race_queue = multiprocessing.Queue()
        p1 = multiprocessing.Process(target=attempt_race_worker, args=(str(attempt_batch), am, ar, aa, race_queue)); p2 = multiprocessing.Process(target=attempt_race_worker, args=(str(attempt_batch), am, ar, aa, race_queue))
        p1.start(); p2.start(); p1.join(); p2.join(); attempt_results = sorted([race_queue.get(), race_queue.get()])
        require(attempt_results == [0, 1], f"T8 concurrent attempt publication results: {attempt_results}")
        expect_fail(lambda: publish_attempt(attempt_batch, am, ar, aa), "immutable target already exists", "T8 attempt overwrite")
        require(validate_batch(attempt_batch)["committed_attempt_count"] == 1, "T8 attempt winner invalid")

        # T9: intent without commit is RECOVERY_REQUIRED; duplicate/corrupt ledger is rejected.
        interrupted_plan = create_batch_plan(args.problem, args.context, "123e4567-e89b-42d3-a456-426614174001")
        interrupted = publish_batch(interrupted_plan, root)
        im, ir, ia = make_attempt(interrupted_plan, 0)
        append_event(interrupted, "QUERY_INTENT", im["attempt_id"], im["relation_identity"])
        append_event(interrupted, "QUERY_SUBMISSION_OBSERVED", im["attempt_id"])
        recovery = validate_batch(interrupted)
        require(recovery["recovery_required"] and recovery["relation_states"][im["relation_identity"]] == "IN_FLIGHT", "T9 interruption not retained")
        corrupted = root / "corrupted"; shutil.copytree(interrupted, corrupted)
        with (corrupted / "batch_ledger.jsonl").open("ab") as stream: stream.write(b"{not-json\n")
        expect_fail(lambda: validate_batch(corrupted), "invalid ledger record", "T9 corrupt tail")
        ledger_plan = create_batch_plan(args.problem, args.context, "123e4567-e89b-42d3-a456-426614174003")
        ledger_batch = publish_batch(ledger_plan, root); lm, lr, la = make_attempt(ledger_plan, 0)
        append_event(ledger_batch, "QUERY_INTENT", lm["attempt_id"], lm["relation_identity"])
        append_event(ledger_batch, "QUERY_SUBMISSION_OBSERVED", lm["attempt_id"])
        publish_attempt(ledger_batch, lm, lr, la)
        duplicate = root / "duplicate"; shutil.copytree(ledger_batch, duplicate)
        with (duplicate / "batch_ledger.jsonl").open("ab") as stream: stream.write((duplicate / "batch_ledger.jsonl").read_bytes().splitlines()[1] + b"\n")
        expect_fail(lambda: validate_batch(duplicate), "ledger event sequence", "T9 duplicate event")

        # T10: synthetic evidence remains diagnostic only and never gains real qualification.
        require(manifest["evidence_type"] == "SYNTHETIC_TEST", "T10 synthetic evidence marker lost")
        require(validate_attempt_contract(manifest, request, audit)["formal_qualification"] == "NOT_GRANTED", "T10 synthetic evidence elevated")

    print(json.dumps({"status": "PASS", "evidence_type": "SYNTHETIC_TEST",
                      **{f"T{i}": "PASS" for i in range(1, 11)},
                      "qualification": "C3_2_1_ATTEMPT_CONTRACT_READY",
                      "real_ros_verified": False}, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
