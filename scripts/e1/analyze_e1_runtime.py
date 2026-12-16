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
EXECUTING_RE = re.compile(
    r"dispatch_id=(\d+).*NavigateToPose.*(?:status|state)[= ](?:EXECUTING|executing)")
RETURN_GOAL_RE = re.compile(
    r"dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=([0-9a-f]+)")
STRUCTURED_STOP_RE = re.compile(
    r"EXPLORATION_SESSION_STOP_REQUESTED\s+"
    r"event_name=(?P<event_name>\S+)\s+"
    r"reason=\"(?P<reason>(?:\\.|[^\"])*)\"\s+"
    r"reason_category=(?P<category>\S+)\s+"
    r"run_id=\"(?P<run_id>[^\"]*)\"\s+"
    r"session_id=\"(?P<session>[^\"]*)\"\s+"
    r"monotonic_timestamp_ns=(?P<timestamp>\d+)\s+"
    r"source_component=(?P<component>\S+)\s+"
    r"source_function=(?P<function>\S+)")


def atomic_json(path: Path, value: object) -> None:
    temporary = path.with_name(path.name + ".tmp")
    payload = json.dumps(value, indent=2, sort_keys=True, allow_nan=False) + "\n"
    with temporary.open("w") as stream:
        stream.write(payload)
        stream.flush()
    temporary.replace(path)


def read_json_record(path: Path) -> tuple[dict, dict]:
    """Read an audit/trace without allowing one damaged trace to hide runtime facts."""
    if not path.is_file():
        return {}, {"path": str(path), "status": "MISSING", "error": "file_missing"}
    try:
        value = json.loads(path.read_text())
    except json.JSONDecodeError as error:
        return {}, {"path": str(path), "status": "MALFORMED_JSON",
                    "error": error.msg, "line": error.lineno,
                    "column": error.colno, "offset": error.pos}
    except (OSError, UnicodeError) as error:
        return {}, {"path": str(path), "status": "UNREADABLE",
                    "error": str(error)}
    if not isinstance(value, dict):
        return {}, {"path": str(path), "status": "INVALID_ROOT",
                    "error": "root_is_not_object"}
    return value, {"path": str(path), "status": "PARSED"}


def parse_structured_stop_events(
    log: str, expected_run_id: str | None, expected_sessions: set[str] | None = None
) -> list[dict]:
    """Parse stop events with an independently supplied Runner identity.

    Candidate-session records are only corroboration.  A DECISION_ACCEPTED line
    is never required for a valid stop event because stopping can happen before
    the first decision.
    """
    events = []
    if not expected_run_id:
        return events
    expected_sessions = expected_sessions or set()
    for match in STRUCTURED_STOP_RE.finditer(log):
        values = match.groupdict()
        if values["event_name"] != "EXPLORATION_SESSION_STOP_REQUESTED":
            continue
        if values["component"] != "frontier_explorer_core":
            continue
        if values["function"] != "FrontierExplorerCore::stop_exploration_session":
            continue
        if not values["reason"] or int(values["timestamp"]) <= 0:
            continue
        if values["run_id"] in {"", "NOT_AVAILABLE"} or values["run_id"] != expected_run_id:
            continue
        if values["session"] == "NOT_AVAILABLE":
            continue
        if values["session"] != "NOT_APPLICABLE" and expected_sessions and values["session"] not in expected_sessions:
            continue
        session_status = (
            "NOT_APPLICABLE" if values["session"] == "NOT_APPLICABLE" else
            "VERIFIED" if values["session"] in expected_sessions else
            "UNVERIFIED")
        events.append({
            "event_name": values["event_name"],
            "reason": bytes(values["reason"], "utf-8").decode("unicode_escape"),
            "reason_category": values["category"],
            "run_id": values["run_id"],
            "session_id": values["session"],
            "candidate_session_status": session_status,
            "monotonic_timestamp_ns": int(values["timestamp"]),
            "source_component": values["component"],
            "source_function": values["function"],
        })
    return events


def analyze(root: Path, expected_run_id: str | None = None) -> dict:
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
    for match in EXECUTING_RE.finditer(log):
        dispatches.setdefault(int(match.group(1)), []).append({"event": "EXECUTING"})

    expected_sessions = {match.group(1) for match in DECISION_RE.finditer(log)}
    structured_stop_events = parse_structured_stop_events(log, expected_run_id, expected_sessions)
    latest_stop_event = structured_stop_events[-1] if structured_stop_events else None
    normal_stop_categories = {"USER_OR_CONTROL_STOP", "INITIALIZATION"}
    primary_stop_event = next(
        (event for event in structured_stop_events
         if event["reason_category"] not in normal_stop_categories),
        structured_stop_events[0] if structured_stop_events else None)
    # Keep both views: cleanup may append a normal Stop after a real recovery
    # failure, but it must not replace the primary causal event.
    structured_stop_event = primary_stop_event

    decisions = []
    evidence_errors = []
    decision_files = sorted(
        (path for path in root.glob("decision_*.json")
         if path.stem.removeprefix("decision_").isdigit()),
        key=lambda path: int(path.stem.split("_")[1]))
    dispatch_by_decision: dict[int, list[dict]] = {}
    for dispatch_id, events in dispatches.items():
        accepted = [event for event in events if event.get("event") == "GOAL_ACCEPTED"]
        executing = [event for event in events if event.get("event") == "EXECUTING"]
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
                "target_dispatched": bool(records),
                "target_accepted": len(accepted) == 1,
                "target_executing": bool(executing),
                "target_terminal": len(terminal) == 1,
            })
            dispatch_by_decision.setdefault(record["decision_id"], []).append(record)
    total_queries = 0
    total_pre_submit_rejections = 0
    total_trusted_results = 0
    total_admissions = 0
    total_updates = 0
    fallback_decisions = 0
    for path in decision_files:
        audit, audit_status = read_json_record(path)
        if audit_status["status"] != "PARSED":
            evidence_errors.append({**audit_status, "record_type": "DECISION_AUDIT"})
        if audit.get("baseline_fallback") is True:
            fallback_decisions += 1
        try:
            decision_id = int(audit.get("decision_id", path.stem.split("_")[1]))
        except (TypeError, ValueError, IndexError):
            decision_id = int(path.stem.split("_")[1])
        trace_path = root / f"decision_{decision_id}_traces.json"
        trace, trace_status = read_json_record(trace_path)
        if trace_status["status"] != "PARSED":
            evidence_errors.append({**trace_status, "record_type": "DECISION_TRACE"})
        trace_status_name = trace_status["status"]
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
            "trace_status": trace_status_name,
            "audit_status": audit_status["status"],
        })

    longest = current = 0
    for dispatch_id in sorted(dispatches):
        records = [item for item in decisions if item["dispatch_id"] == dispatch_id]
        decision = records[0] if len(records) == 1 else None
        current = current + 1 if decision and decision["strict_navigation_closure"] else 0
        longest = max(longest, current)
    start_confirmed = bool(re.search(r'CONTROL_STATE .*"state":"running".*"reason":"start"', log))
    boundary_events = []
    for line in log.splitlines():
        if "Published episode boundary event: " in line:
            try:
                boundary_events.append(json.loads(line.split("Published episode boundary event: ", 1)[1]))
            except (ValueError, TypeError):
                pass
    satisficing_stop = any(e.get("event") == "OURS_SATISFICING_STOP" and
        e.get("schema") == "tag_ch2_episode_boundary_event_v1" and
        e.get("clock_domain") == "ROS_SIM_TIME" and isinstance(e.get("sim_time_ns"), int) and
        e["sim_time_ns"] > 0 and (expected_run_id is None or e.get("episode_id") == expected_run_id)
        for e in boundary_events)
    natural_exhaustion = "No more frontiers found" in log
    exploration_phase_complete = (natural_exhaustion or satisficing_stop) and "Exploration finished, returning to start pose" in log
    return_goal = re.search(r"dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=([0-9a-f]+).*\n.*Return-to-start goal accepted", log)
    if return_goal is None:
        return_goal = re.search(r"Exploration finished, returning to start pose.*\n.*dispatch_id=(\d+) NavigateToPose goal accepted goal_uuid=([0-9a-f]+).*\n.*Return-to-start goal accepted", log, re.S)
    return_dispatch = None
    return_uuid = None
    if return_goal:
        return_dispatch, return_uuid = int(return_goal.group(1)), return_goal.group(2)
    return_success = bool(return_uuid and re.search(
        rf"Returned to start pose.*\n.*dispatch_id={return_dispatch} NavigateToPose terminal_status=4 goal_uuid={return_uuid}", log))
    episode_complete = bool(start_confirmed and exploration_phase_complete and return_success and
        not (satisficing_stop and natural_exhaustion))
    legacy_recovery_exhausted_observed = bool(re.search(
        r"(?:^|[\s:(])EXPLORATION_RECOVERY_EXHAUSTED(?:$|[:\s)])", log))
    legacy_redecision_exhausted_observed = bool(re.search(
        r"(?:^|[\s:])REDECISION_EXHAUSTED(?:$|[:\s])", log))
    structured_recovery_exhausted = bool(
        primary_stop_event and
        primary_stop_event["reason_category"] == "RECOVERY_BUDGET_EXHAUSTED" and
        primary_stop_event["reason"].startswith("EXPLORATION_RECOVERY_EXHAUSTED:"))
    recovery_exhausted_observed = legacy_recovery_exhausted_observed or structured_recovery_exhausted
    termination_reason = ("OURS_SATISFICING_STOP" if satisficing_stop else "FRONTIER_EXHAUSTED") if episode_complete else (
        "EXPLORATION_RECOVERY_EXHAUSTED" if recovery_exhausted_observed else
        "REDECISION_EXHAUSTED" if legacy_redecision_exhausted_observed else "NOT_CONFIRMED")
    return {
        "schema": "tag_ch2_e1_controlled_runtime_summary_v1",
        "evidence_root": str(root),
        "decisions": decisions,
        "episode_completion": {
            "start_confirmed": start_confirmed,
            "satisficing_stop": satisficing_stop,
            "frontier_exhausted": natural_exhaustion,
            "exploration_phase_complete": exploration_phase_complete,
            "return_goal_dispatch_id": return_dispatch,
            "return_goal_uuid": return_uuid,
            "return_success": return_success,
            "episode_complete": episode_complete,
            "termination_reason": termination_reason,
            "termination_confidence": "CONFIRMED" if episode_complete else "NOT_CONFIRMED",
            "explorer_stop_event_observed": structured_stop_event is not None,
            "explorer_stop_reason": structured_stop_event["reason"] if structured_stop_event else (
                "EXPLORATION_RECOVERY_EXHAUSTED" if legacy_recovery_exhausted_observed else None),
            "explorer_stop_category": structured_stop_event["reason_category"] if structured_stop_event else (
                "RECOVERY_BUDGET_EXHAUSTED" if legacy_recovery_exhausted_observed else None),
            "explorer_stop_timestamp": structured_stop_event["monotonic_timestamp_ns"] if structured_stop_event else None,
            "expected_run_id": expected_run_id,
            "observed_run_id": structured_stop_event["run_id"] if structured_stop_event else None,
            "run_identity_verified": structured_stop_event is not None and expected_run_id is not None,
            "candidate_session_status": (
                primary_stop_event["candidate_session_status"] if primary_stop_event else "NOT_VERIFIED"),
            "primary_explorer_stop_event": primary_stop_event,
            "latest_explorer_stop_event": latest_stop_event,
            "explorer_stop_evidence_path": str(log_path) if structured_stop_event else None,
            "explorer_stop_confidence": "STRUCTURED_EVENT" if structured_stop_event else (
                "LEGACY_LOG_EVIDENCE" if legacy_recovery_exhausted_observed else None),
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
            "target_dispatched_count": sum(
                record.get("target_dispatched", False)
                for records in dispatch_by_decision.values() for record in records),
            "target_accepted_count": sum(
                record.get("target_accepted", False) for records in dispatch_by_decision.values() for record in records),
            "target_executing_count": sum(
                record.get("target_executing", False) for records in dispatch_by_decision.values() for record in records),
            "target_terminal_count": sum(
                record.get("target_terminal", False) for records in dispatch_by_decision.values() for record in records),
            "strict_navigation_success_count": sum(
                item["strict_navigation_closure"] for item in decisions),
            "refined_navigation_success_count": sum(
                item["refined_navigation_closure"] for item in decisions),
            "longest_consecutive_strict_successes": longest,
            "recovery_exhausted_observed": recovery_exhausted_observed,
            "redecision_exhausted_observed": legacy_redecision_exhausted_observed,
            "explorer_stop_event_observed": structured_stop_event is not None,
            "explorer_stop_reason": structured_stop_event["reason"] if structured_stop_event else None,
            "explorer_stop_category": structured_stop_event["reason_category"] if structured_stop_event else None,
            "explorer_stop_timestamp": structured_stop_event["monotonic_timestamp_ns"] if structured_stop_event else None,
            "expected_run_id": expected_run_id,
            "observed_run_id": structured_stop_event["run_id"] if structured_stop_event else None,
            "run_identity_verified": structured_stop_event is not None and expected_run_id is not None,
            "candidate_session_status": (
                primary_stop_event["candidate_session_status"] if primary_stop_event else "NOT_VERIFIED"),
            "primary_explorer_stop_event": primary_stop_event,
            "latest_explorer_stop_event": latest_stop_event,
            "explorer_stop_confidence": "STRUCTURED_EVENT" if structured_stop_event else None,
            "trace_parse_error_count": sum(
                item["record_type"] == "DECISION_TRACE" for item in evidence_errors),
            "evidence_degraded": bool(evidence_errors),
        },
        "evidence_quality": {
            "state": "EVIDENCE_DEGRADED" if evidence_errors else "EVIDENCE_COMPLETE",
            "scientific_metrics_admission": "NOT_GRANTED" if evidence_errors else "ELIGIBLE_FOR_REVIEW",
            "errors": evidence_errors,
        },
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--evidence-root", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--run-id", required=True)
    args = parser.parse_args()
    summary = analyze(args.evidence_root.resolve(), expected_run_id=args.run_id)
    atomic_json(args.output, summary)
    print(json.dumps(summary["statistics"], sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
