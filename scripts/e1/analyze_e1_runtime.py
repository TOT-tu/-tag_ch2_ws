#!/usr/bin/env python3
"""Build a strict decision-to-navigation closure summary from E1 raw evidence."""
from __future__ import annotations

import argparse
import json
import re
from pathlib import Path


DECISION_RE = re.compile(
    r"DECISION_ACCEPTED session=(\S+) batch=(\d+) decision=(\d+) opportunity=(\d+) "
    r"attempt=(\d+) sequence_index=(\d+) source_index=(\d+) dispatch_id=(\d+)")
GOAL_RE = re.compile(
    r"dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=([0-9a-f]+)")
TERMINAL_RE = re.compile(
    r"dispatch_id=(\d+) NavigateToPose terminal_status=(\d+) goal_uuid=(\S+)")
RETURN_GOAL_RE = re.compile(
    r"dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=([0-9a-f]+)")


def atomic_json(path: Path, value: object) -> None:
    temporary = path.with_name(path.name + ".tmp")
    temporary.write_text(
        json.dumps(value, indent=2, sort_keys=True, allow_nan=False) + "\n")
    temporary.replace(path)


def analyze(root: Path) -> dict:
    log_path = root / "frontier_explorer.log"
    if not log_path.is_file():
        log_path = root / "explorer.log"
    log = log_path.read_text(errors="replace")
    dispatches: dict[int, list[dict]] = {}
    for match in DECISION_RE.finditer(log):
        session, batch, decision, opportunity, attempt, sequence, source, dispatch = match.groups()
        dispatches.setdefault(int(dispatch), []).append({
            "session_id": session,
            "batch_id": int(batch),
            "decision_id": int(decision),
            "navigation_opportunity_id": int(opportunity),
            "decision_attempt_index": int(attempt),
            "selected_sequence_index": int(sequence),
            "selected_source_index": int(source),
            "dispatch_id": int(dispatch),
        })
    for match in GOAL_RE.finditer(log):
        dispatch, uuid = match.groups()
        dispatches.setdefault(int(dispatch), []).append({"event": "GOAL_ACCEPTED", "navigate_goal_uuid": uuid})
    for match in TERMINAL_RE.finditer(log):
        dispatch, status, uuid = match.groups()
        dispatches.setdefault(int(dispatch), []).append({
            "event": "TERMINAL", "navigate_terminal_status": int(status), "terminal_goal_uuid": uuid})

    decisions = []
    decision_files = sorted(
        (path for path in root.glob("decision_*.json")
         if path.stem.removeprefix("decision_").isdigit()),
        key=lambda path: int(path.stem.split("_")[1]))
    dispatch_by_decision: dict[int, list[dict]] = {}
    for dispatch_id, events in dispatches.items():
        accepted = [event for event in events if event.get("event") == "GOAL_ACCEPTED"]
        terminal = [event for event in events if event.get("event") == "TERMINAL"]
        records = [event for event in events if "decision_id" in event]
        if len(records) == 1:
            record = dict(records[0])
            record.update({
                "dispatch_id": dispatch_id,
                "navigate_goal_uuid": accepted[0].get("navigate_goal_uuid") if len(accepted) == 1 else None,
                "navigate_terminal_status": terminal[0].get("navigate_terminal_status") if len(terminal) == 1 else None,
                "terminal_goal_uuid": terminal[0].get("terminal_goal_uuid") if len(terminal) == 1 else None,
                "dispatch_identity_valid": len(accepted) == 1 and len(terminal) == 1,
            })
            dispatch_by_decision.setdefault(record["decision_id"], []).append(record)
    total_queries = 0
    total_pre_submit_rejections = 0
    total_trusted_results = 0
    total_admissions = 0
    total_updates = 0
    fallback_decisions = 0
    for path in decision_files:
        audit = json.loads(path.read_text())
        if audit.get("baseline_fallback") is True:
            fallback_decisions += 1
        decision_id = int(audit["decision_id"])
        trace_path = root / f"decision_{decision_id}_traces.json"
        trace = json.loads(trace_path.read_text()) if trace_path.is_file() else {}
        queries = trace.get("query_trace", [])
        updates = trace.get("cost_update_trace", [])
        actual_updates = [
            update for update in updates
            if update.get("cost_before") != update.get("cost_after")]
        submitted = sum(bool(query.get("submitted")) for query in queries)
        pre_submit_rejections = sum(
            not bool(query.get("submitted")) and bool(query.get("stop_or_failure_reason"))
            for query in queries)
        trusted_results = sum(
            bool(query.get("submitted")) and query.get("original_b3_status") == "SUCCESS"
            for query in queries)
        admissions = sum(bool(query.get("admission_accepted")) for query in queries)
        total_queries += submitted
        total_pre_submit_rejections += pre_submit_rejections
        total_trusted_results += trusted_results
        total_admissions += admissions
        total_updates += len(actual_updates)
        candidates = dispatch_by_decision.get(decision_id, [])
        dispatch = candidates[0] if len(candidates) == 1 else {}
        uuid = dispatch.get("navigate_goal_uuid")
        terminal_uuid = dispatch.get("terminal_goal_uuid")
        terminal = dispatch.get("navigate_terminal_status")
        selected = audit.get("status") in (1, 2)
        cleanup = audit.get("query_cleanup_confirmed") is True
        strict = bool(
            selected and cleanup and dispatch and dispatch.get("session_id") == audit.get("session_id") and
            dispatch.get("batch_id") == audit.get("batch_id") and
            dispatch.get("decision_id") == decision_id and
            dispatch.get("selected_source_index") == audit.get("selected_source_index") and
            dispatch.get("dispatch_identity_valid") is True and uuid and uuid == terminal_uuid and terminal == 4)
        adopted_kind = trace.get("final_adopted_dp_matrix_kind")
        adopted_revision = trace.get("final_adopted_dp_matrix_revision")
        revocations = trace.get("revocation_trace", []) or []
        refreezes = trace.get("refreeze_trace", []) or []
        revoked = any(item.get("revoked") is True or str(item.get("status", "")).upper() in {"REVOKED", "INVALIDATED"} for item in revocations if isinstance(item, dict))
        query_freezes = {item.get("freeze_id") for item in queries if item.get("freeze_id") is not None}
        final_freeze = trace.get("final_freeze_id")
        freeze_identity_valid = not final_freeze or not query_freezes or final_freeze in query_freezes
        refined = bool(
            strict and actual_updates and adopted_kind == "WORKING" and
            isinstance(adopted_revision, int) and adopted_revision > 0 and
            not revoked and freeze_identity_valid)
        reason = str(audit.get("reason", ""))
        reason_parts = reason.split(":", 2)
        decisions.append({
            "session_id": audit.get("session_id"),
            "batch_id": audit.get("batch_id"),
            "decision_id": decision_id,
            "navigation_opportunity_id": dispatch.get("navigation_opportunity_id"),
            "decision_attempt_index": dispatch.get("decision_attempt_index"),
            "request_mode": audit.get("request_mode"),
            "baseline_fallback": audit.get("baseline_fallback") is True,
            "stop_reason": reason_parts[0] if reason_parts else None,
            "terminal_stage": reason_parts[1] if len(reason_parts) > 1 else None,
            "selection_status": audit.get("status"),
            "planner_submitted_count": submitted,
            "planner_pre_submit_rejection_count": pre_submit_rejections,
            "trusted_planning_result_count": trusted_results,
            "B3_status": [query.get("original_b3_status") for query in queries],
            "admission_status": [query.get("admission_kind") for query in queries],
            "admission_accepted_count": admissions,
            "matrix_update_count": len(actual_updates),
            "final_adopted_dp_matrix_kind": adopted_kind,
            "final_adopted_dp_matrix_revision": adopted_revision,
            "final_adopted_dp_matrix_digest": trace.get("final_adopted_dp_matrix_digest"),
            "revocation_count": len(revocations),
            "refreeze_count": len(refreezes),
            "freeze_identity_valid": freeze_identity_valid,
            "selected_source_index": dispatch.get("selected_source_index", audit.get("selected_source_index")),
            "dispatch_id": dispatch.get("dispatch_id"),
            "navigate_goal_uuid": uuid,
            "navigate_terminal_status": terminal,
            "query_cleanup_confirmed": cleanup,
            "strict_navigation_closure": strict,
            "refined_navigation_closure": refined,
            "trace_path": str(trace_path) if trace_path.is_file() else None,
        })

    longest = current = 0
    for dispatch_id in sorted(dispatches):
        records = [item for item in decisions if item["dispatch_id"] == dispatch_id]
        decision = records[0] if len(records) == 1 else None
        current = current + 1 if decision and decision["strict_navigation_closure"] else 0
        longest = max(longest, current)
    start_confirmed = bool(re.search(r'CONTROL_STATE .*"state":"running".*"reason":"start"', log))
    exploration_phase_complete = "No more frontiers found" in log and "Exploration finished, returning to start pose" in log
    return_goal = re.search(r"dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=([0-9a-f]+).*\n.*Return-to-start goal accepted", log)
    if return_goal is None:
        return_goal = re.search(r"Exploration finished, returning to start pose.*\n.*dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=([0-9a-f]+).*\n.*Return-to-start goal accepted", log, re.S)
    return_dispatch = None
    return_uuid = None
    if return_goal:
        return_dispatch, return_uuid = int(return_goal.group(1)), return_goal.group(2)
    return_success = bool(return_uuid and re.search(
        rf"Returned to start pose.*\n.*dispatch_id={return_dispatch} NavigateToPose terminal_status=4 goal_uuid={return_uuid}", log))
    episode_complete = bool(start_confirmed and exploration_phase_complete and return_success)
    recovery_exhausted_observed = bool(re.search(
        r"(?:^|[\s:(])EXPLORATION_RECOVERY_EXHAUSTED(?:$|[:\s)])", log))
    legacy_redecision_exhausted_observed = bool(re.search(
        r"(?:^|[\s:])REDECISION_EXHAUSTED(?:$|[:\s])", log))
    termination_reason = "FRONTIER_EXHAUSTED" if episode_complete else (
        "EXPLORATION_RECOVERY_EXHAUSTED" if recovery_exhausted_observed else
        "REDECISION_EXHAUSTED" if legacy_redecision_exhausted_observed else "NOT_CONFIRMED")
    return {
        "schema": "tag_ch2_e1_controlled_runtime_summary_v1",
        "evidence_root": str(root),
        "decisions": decisions,
        "episode_completion": {
            "start_confirmed": start_confirmed,
            "exploration_phase_complete": exploration_phase_complete,
            "return_goal_dispatch_id": return_dispatch,
            "return_goal_uuid": return_uuid,
            "return_success": return_success,
            "episode_complete": episode_complete,
            "termination_reason": termination_reason,
            "termination_confidence": "CONFIRMED" if episode_complete else "NOT_CONFIRMED",
            "source_file": str(log_path),
        },
        "statistics": {
            "formal_decision_request_count": len(decision_files),
            "planner_submission_count": total_queries,
            "planner_pre_submit_rejection_count": total_pre_submit_rejections,
            "trusted_planning_result_count": total_trusted_results,
            "trusted_admission_count": total_admissions,
            "actual_matrix_update_count": total_updates,
            "baseline_fallback_decision_count": fallback_decisions,
            "final_working_matrix_decision_count": sum(
                item["final_adopted_dp_matrix_kind"] == "WORKING" for item in decisions),
            "navigate_submission_count": len(dispatches),
            "strict_navigation_success_count": sum(
                item["strict_navigation_closure"] for item in decisions),
            "refined_navigation_success_count": sum(
                item["refined_navigation_closure"] for item in decisions),
            "longest_consecutive_strict_successes": longest,
            "recovery_exhausted_observed": recovery_exhausted_observed,
            "redecision_exhausted_observed": legacy_redecision_exhausted_observed,
        },
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--evidence-root", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    summary = analyze(args.evidence_root.resolve())
    atomic_json(args.output, summary)
    print(json.dumps(summary["statistics"], sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
