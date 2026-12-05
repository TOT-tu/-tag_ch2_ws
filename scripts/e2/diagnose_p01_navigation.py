#!/usr/bin/env python3
"""Offline, deterministic P01 navigation evidence analysis.

This tool only reads an archived evidence directory.  It never imports ROS,
starts a process, or mutates an input file.  Missing ROS recordings are kept
as explicit NOT_RECORDED values rather than inferred from aggregate mileage.
"""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
import math
import re
from pathlib import Path


FRONTIER_SEND = re.compile(
    r"\[(?P<t>[0-9.]+)\].*Sending frontier goal .*frontier reference=\((?P<rx>-?[0-9.]+), (?P<ry>-?[0-9.]+)\), dispatch=\((?P<x>-?[0-9.]+), (?P<y>-?[0-9.]+)\), size=(?P<size>\d+)"
)
ACCEPT = re.compile(r"\[(?P<t>[0-9.]+)\].*dispatch_id=(?P<id>\d+) .*goal accepted goal_uuid=(?P<uuid>[0-9a-f]+)")
TERMINAL = re.compile(r"\[(?P<t>[0-9.]+)\].*dispatch_id=(?P<id>\d+) .*terminal_status=(?P<status>\d+) goal_uuid=(?P<uuid>[0-9a-f]+)")
FAIL = re.compile(r"\[(?P<t>[0-9.]+)\].*Failed to make progress")
RECOVERY = re.compile(r"\[(?P<t>[0-9.]+)\].*Running (?P<kind>spin|wait|backup)")
CLEAR = re.compile(r"\[(?P<t>[0-9.]+)\].*Received request to clear entirely the (?P<kind>local|global)_costmap")
REPLAN = re.compile(r"\[(?P<t>[0-9.]+)\].*Received a goal, begin computing control effort")


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def read_json(path: Path):
    try:
        return json.loads(path.read_text())
    except (OSError, json.JSONDecodeError):
        return None


def parse_frontier(log: Path):
    rows = {}
    events = []
    for line_no, line in enumerate(log.read_text(errors="replace").splitlines(), 1):
        for pattern, kind in ((FRONTIER_SEND, "SEND"), (ACCEPT, "ACCEPT"), (TERMINAL, "TERMINAL")):
            m = pattern.search(line)
            if not m:
                continue
            d = m.groupdict()
            t = float(d["t"])
            if kind == "SEND":
                did = len(rows) + 1
                rows[did] = {"dispatch_id": did, "goal_kind": "frontier", "frontier_reference_x": float(d["rx"]), "frontier_reference_y": float(d["ry"]), "goal_x": float(d["x"]), "goal_y": float(d["y"]), "frontier_size": int(d["size"]), "send_wall_epoch_s": t, "accept_wall_epoch_s": None, "terminal_wall_epoch_s": None, "goal_uuid": None, "terminal_status": None, "error_code": None, "error_message": None}
            elif kind == "ACCEPT":
                did = int(d["id"])
                rows.setdefault(did, {"dispatch_id": did})
                rows[did].update(goal_uuid=d["uuid"], accept_wall_epoch_s=t)
            else:
                did = int(d["id"])
                rows.setdefault(did, {"dispatch_id": did})
                rows[did].update(terminal_wall_epoch_s=t, terminal_status=int(d["status"]), goal_uuid=d["uuid"])
                if int(d["status"]) == 6:
                    rows[did].update(error_code=105, error_message="frontier finished status 6; error_code=105")
            events.append({"dispatch_id": int(d.get("id") or len(rows)), "event_type": kind, "wall_epoch_s": t, "source_file": str(log), "source_line": line_no, "raw_message": line})
    return [rows[k] for k in sorted(rows)], events


def parse_benchmark(log: Path, dispatches):
    lines = log.read_text(errors="replace").splitlines()
    events = []
    # Active dispatch is defined by accepted goal intervals. This is a wall
    # clock association only; no simulation-time substitution is performed.
    intervals = []
    for d in dispatches:
        start = d.get("accept_wall_epoch_s") or d.get("send_wall_epoch_s")
        end = d.get("terminal_wall_epoch_s") or float("inf")
        intervals.append((start, end, d["dispatch_id"]))
    def owner(t):
        for start, end, did in intervals:
            if start <= t <= end:
                return did
        return None
    for line_no, line in enumerate(lines, 1):
        match = None
        kind = None
        for p, k in ((FAIL, "PROGRESS_FAILURE"), (RECOVERY, "RECOVERY"), (CLEAR, "COSTMAP_CLEAR"), (REPLAN, "FOLLOW_PATH_START")):
            match = p.search(line)
            if match:
                kind = k
                break
        if not match:
            continue
        t = float(match.group("t"))
        did = owner(t)
        extra = match.groupdict()
        events.append({"dispatch_id": did, "event_type": kind, "wall_epoch_s": t, "source_file": str(log), "source_line": line_no, "raw_message": line, **{k: v for k, v in extra.items() if k != "t"}})
    return events


def write_csv(path: Path, fieldnames, rows):
    with path.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=fieldnames)
        w.writeheader()
        w.writerows({k: row.get(k, "NOT_RECORDED") for k in fieldnames} for row in rows)


def analyze_timeseries(path: Path, out: Path):
    rows = []
    with path.open(newline="") as f:
        for r in csv.DictReader(f):
            rows.append({"sim_time_s": float(r["sim_time_s"]), "wall_time_s": float(r["wall_time_s"]), "distance_m": float(r["distance_m"])})
    segments = []
    for a, b in zip(rows, rows[1:]):
        dt_sim = b["sim_time_s"] - a["sim_time_s"]
        dt_wall = b["wall_time_s"] - a["wall_time_s"]
        dl = b["distance_m"] - a["distance_m"]
        segments.append({"sim_start_s": a["sim_time_s"], "sim_end_s": b["sim_time_s"], "wall_start_s": a["wall_time_s"], "wall_end_s": b["wall_time_s"], "delta_sim_s": dt_sim, "delta_wall_s": dt_wall, "delta_distance_m": dl, "observed_speed_mps": (dl / dt_sim if dt_sim > 0 else None), "rtf": (dt_sim / dt_wall if dt_wall > 0 else None), "sim_time_monotonic": dt_sim >= 0, "distance_monotonic": dl >= -1e-9})
    write_csv(out, list(segments[0]) if segments else ["sim_start_s"], segments)
    return rows, segments


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--evidence-root", type=Path, required=True)
    ap.add_argument("--output", type=Path, required=True)
    args = ap.parse_args()
    root = args.evidence_root.resolve()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    episode = root / "capture" / "episode"
    frontier_log = episode / "frontier_explorer.log"
    benchmark_log = episode / "benchmark.log"
    dispatches, frontier_events = parse_frontier(frontier_log)
    nav_events = parse_benchmark(benchmark_log, dispatches)
    for d in dispatches:
        d.update({"goal_yaw": "NOT_RECORDED", "start_x": "NOT_RECORDED", "start_y": "NOT_RECORDED", "start_yaw": "NOT_RECORDED", "final_x": "NOT_RECORDED", "final_y": "NOT_RECORDED", "final_yaw": "NOT_RECORDED", "sim_duration_s": "NOT_ALIGNED", "net_displacement_m": "NOT_RECORDED", "odom_travel_distance_m": "NOT_RECORDED", "goal_position_error_m": "NOT_RECORDED", "goal_yaw_error_rad": "NOT_RECORDED", "progress_failure_count": sum(e["event_type"] == "PROGRESS_FAILURE" and e.get("dispatch_id") == d["dispatch_id"] for e in nav_events), "local_costmap_clear_count": sum(e["event_type"] == "COSTMAP_CLEAR" and e.get("dispatch_id") == d["dispatch_id"] and e.get("kind") == "local" for e in nav_events), "global_costmap_clear_count": sum(e["event_type"] == "COSTMAP_CLEAR" and e.get("dispatch_id") == d["dispatch_id"] and e.get("kind") == "global" for e in nav_events), "spin_count": sum(e["event_type"] == "RECOVERY" and e.get("dispatch_id") == d["dispatch_id"] and e.get("kind") == "spin" for e in nav_events), "wait_count": sum(e["event_type"] == "RECOVERY" and e.get("dispatch_id") == d["dispatch_id"] and e.get("kind") == "wait" for e in nav_events), "backup_count": sum(e["event_type"] == "RECOVERY" and e.get("dispatch_id") == d["dispatch_id"] and e.get("kind") == "backup" for e in nav_events), "evidence_quality": "PARTIAL_RUNTIME_LOG", "missing_fields": "goal_yaw;pose_sequence;sim_alignment;costmap_snapshot"})
        if d.get("accept_wall_epoch_s") is not None and d.get("terminal_wall_epoch_s") is not None:
            d["wall_duration_s"] = d["terminal_wall_epoch_s"] - d["accept_wall_epoch_s"]
        else:
            d["wall_duration_s"] = "NOT_RECORDED"
        d["termination_reason"] = {4: "SUCCEEDED", 5: "CANCELED_ON_EXTERNAL_STOP", 6: "ABORTED_PROGRESS_OR_NAV2_FAILURE"}.get(d.get("terminal_status"), "NOT_RECORDED")
    dispatch_fields = ["dispatch_id", "goal_uuid", "goal_kind", "frontier_reference_x", "frontier_reference_y", "goal_x", "goal_y", "goal_yaw", "frontier_size", "send_wall_epoch_s", "accept_wall_epoch_s", "terminal_wall_epoch_s", "wall_duration_s", "sim_duration_s", "start_x", "start_y", "start_yaw", "final_x", "final_y", "final_yaw", "net_displacement_m", "odom_travel_distance_m", "goal_position_error_m", "goal_yaw_error_rad", "progress_failure_count", "local_costmap_clear_count", "global_costmap_clear_count", "spin_count", "wait_count", "backup_count", "terminal_status", "error_code", "termination_reason", "evidence_quality", "missing_fields"]
    write_csv(out / "P01_NAVIGATION_DISPATCH_SUMMARY.csv", dispatch_fields, dispatches)
    timeline = []
    for e in frontier_events + nav_events:
        e.update(event_index=len(timeline) + 1, component="frontier_explorer" if e["event_type"] in {"SEND", "ACCEPT", "TERMINAL"} else "nav2", wall_relative_s="NOT_ALIGNED", sim_time_s="NOT_ALIGNED", monotonic_time_s="NOT_RECORDED", time_source="wall_log_timestamp", time_alignment_method="NOT_ALIGNED", time_alignment_uncertainty_s="UNKNOWN", goal_x="NOT_RECORDED", goal_y="NOT_RECORDED", goal_yaw="NOT_RECORDED", robot_x="NOT_RECORDED", robot_y="NOT_RECORDED", robot_yaw="NOT_RECORDED", terminal_status="NOT_RECORDED", error_code="NOT_RECORDED", event_description=e["event_type"])
        timeline.append(e)
    timeline.sort(key=lambda x: x["wall_epoch_s"])
    fields = ["event_index", "dispatch_id", "goal_uuid", "component", "event_type", "event_description", "wall_epoch_s", "wall_relative_s", "sim_time_s", "monotonic_time_s", "time_source", "time_alignment_method", "time_alignment_uncertainty_s", "goal_x", "goal_y", "goal_yaw", "robot_x", "robot_y", "robot_yaw", "terminal_status", "error_code", "source_file", "source_line", "raw_message"]
    write_csv(out / "P01_NAVIGATION_EVENT_TIMELINE.csv", fields, [{k: e.get(k, "NOT_RECORDED") for k in fields} for e in timeline])
    cycles = []
    for e in nav_events:
        if e["event_type"] == "PROGRESS_FAILURE":
            cycles.append({"dispatch_id": e.get("dispatch_id") or "NOT_ALIGNED", "recovery_cycle_id": sum(1 for x in cycles if x["dispatch_id"] == e.get("dispatch_id")) + 1, "trigger_time": e["wall_epoch_s"], "trigger_error": "Failed to make progress", "recovery_type": "OBSERVED_FOLLOWING_EVENT", "recovery_start": "NOT_RECORDED", "recovery_end": "NOT_RECORDED", "recovery_status": "NOT_VERIFIED", "next_follow_path_start": "NOT_RECORDED", "next_progress_failure_time": "NOT_RECORDED", "wall_duration_s": "NOT_RECORDED", "sim_duration_s": "NOT_ALIGNED", "source_file": e["source_file"], "source_line_start": e["source_line"], "source_line_end": e["source_line"]})
    write_csv(out / "P01_NAV2_RECOVERY_CYCLES.csv", list(cycles[0]) if cycles else ["dispatch_id"], cycles)
    ts_rows, ts_segments = analyze_timeseries(episode / "metrics" / "episode_timeseries.csv", out / "P01_ODOMETRY_MOVEMENT_SEGMENTS.csv")
    all_files = []
    for p in sorted(root.rglob("*")):
        if p.is_file():
            all_files.append({"relative_path": str(p.relative_to(root)), "source_repository": "TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO", "source_commit": "34d69423d1bc987aefa9d0ba55e1c9abb043b57b", "exists": True, "size_bytes": p.stat().st_size, "sha256": sha256(p), "evidence_type": "ORIGINAL_LOG" if p.suffix in {".log", ".csv", ".jsonl", ".txt"} else "STRUCTURED_TEST_RESULT", "recording_scope": "P01 offline archive", "completeness": "PARTIAL" if p.name in {"frontier_explorer.log", "benchmark.log", "episode_timeseries.csv"} else "AVAILABLE", "limitations": "No complete pose/TF/cmd_vel/costmap snapshots" if p.name in {"frontier_explorer.log", "episode_timeseries.csv"} else ""})
    missing = ["/odom time series with x,y,yaw", "/tf and /tf_static recording", "/cmd_vel recording", "/map snapshot", "/global_costmap/costmap snapshot", "/local_costmap/costmap snapshot", "NavigateToPose feedback/result payload", "planner path and goal yaw", "runtime parameter dump"]
    json.dump({"schema": "tag_ch2_p01_evidence_inventory_v1", "available_evidence": [x for x in all_files if x["completeness"] == "AVAILABLE"], "partial_evidence": [x for x in all_files if x["completeness"] == "PARTIAL"], "missing_evidence": [{"item": x, "classification": "NOT_RECORDED"} for x in missing], "unknown": []}, (out / "P01_EVIDENCE_INVENTORY.json").open("w"), indent=2)
    progress_stats = {str(i): sum(e["event_type"] == "PROGRESS_FAILURE" and e.get("dispatch_id") == i for e in nav_events) for i in range(1, 9)}
    json.dump({"schema": "tag_ch2_p01_nav2_recovery_statistics_v1", "observed_progress_failure_count_by_dispatch": progress_stats, "observed_recovery_types": {k: sum(e["event_type"] == "RECOVERY" and e.get("kind") == k for e in nav_events) for k in ("spin", "wait", "backup")}, "observed_costmap_clear_count": sum(e["event_type"] == "COSTMAP_CLEAR" for e in nav_events), "verified_bt_retry_count": "NOT_VERIFIED", "limitations": ["benchmark log exposes controller/recovery messages but not complete BT execution trace", "timeseries has cumulative mileage without pose sequence"]}, (out / "P01_NAV2_RECOVERY_STATISTICS.json").open("w"), indent=2)
    suppression_runtime_value = False
    json.dump({"schema": "tag_ch2_p01_nav2_configuration_audit_v1", "parameters": [{"node": "controller_server", "parameter": "progress_checker", "value": "nav2_controller::SimpleProgressChecker", "source_kind": "RUNTIME_RECORDED", "source_path": "capture/episode/benchmark.log:191", "runtime_verified": True, "relevance_to_failure": "Progress Checker emitted Failed to make progress", "uncertainty": "Numeric movement radius/time allowance are not printed in retained log"}, {"node": "controller_server", "parameter": "goal_checker", "value": "nav2_controller::SimpleGoalChecker", "source_kind": "RUNTIME_RECORDED", "source_path": "capture/episode/benchmark.log:193", "runtime_verified": True, "relevance_to_failure": "Could explain near-goal terminal behavior, but no pose/yaw result retained", "uncertainty": "Numeric tolerances and stateful flag not recorded"}, {"node": "controller_server", "parameter": "FollowPath", "value": "nav2_mppi_controller::MPPIController", "source_kind": "RUNTIME_RECORDED", "source_path": "capture/episode/benchmark.log:195", "runtime_verified": True, "relevance_to_failure": "Controller reset follows each progress failure", "uncertainty": "Full MPPI parameters not recorded"}, {"node": "collision_monitor", "parameter": "FootprintApproach", "value": "configured and active", "source_kind": "RUNTIME_RECORDED", "source_path": "capture/episode/benchmark.log:264-351", "runtime_verified": True, "relevance_to_failure": "Approach/normal transitions observed late in run", "uncertainty": "No command velocity or collision zone trace"}, {"node": "frontier_explorer", "parameter": "frontier_suppression_enabled", "value": suppression_runtime_value, "source_kind": "SOURCE_DEFAULT_INFERRED", "source_path": "/home/robot/frontier_exploration_ros2/config/params.yaml:111", "runtime_verified": False, "relevance_to_failure": "If unchanged, failed frontiers are not suppressed in Original P01", "uncertainty": "P01 did not retain a runtime parameter dump"}, {"node": "frontier_explorer", "parameter": "frontier_suppression_no_progress_timeout_s", "value": 20.0, "unit": "s", "source_kind": "SOURCE_DEFAULT_INFERRED", "source_path": "/home/robot/frontier_exploration_ros2/config/params.yaml:244", "runtime_verified": False, "relevance_to_failure": "Inactive while suppression is disabled", "uncertainty": "Runtime override not recorded"}]}, (out / "P01_NAV2_CONFIGURATION_AUDIT.json").open("w"), indent=2)
    (out / "P01_GOAL_REGION_ANALYSIS.md").write_text("""# P01 goal-region analysis\n\nThe retained frontier log records dispatch 6 `(4.76,11.46)`, dispatch 7 `(5.76,10.61)`, and dispatch 8 `(5.41,10.41)` plus frontier references and sizes. Goal yaw, robot pose sequence, map/costmap snapshots, path and footprint are not recorded. Therefore spatial reachability, goal yaw error, obstacle inflation and exact adjacency cannot be verified. The coordinates are numerically nearby, but that is not proof of a shared frontier cluster or common obstacle. `SPATIAL_DIAGNOSTIC=NOT_VERIFIED`.\n""")
    (out / "P01_MISSING_EVIDENCE_AND_NEXT_CAPTURE_PLAN.md").write_text("""# Missing evidence and next capture plan\n\nNot recorded in P01: `/odom` pose sequence, `/tf`, `/tf_static`, `/cmd_vel`, map/costmap snapshots, NavigateToPose feedback/result payload, planner paths, goal yaw, numeric Progress/Goal Checker parameters, and complete BT trace. The next controlled run should record only these bounded topics/events with sim and wall timestamps; topic names must be checked at runtime first. This plan does not authorize a rerun.\n""")
    (out / "P01_ROOT_CAUSE_EVIDENCE_MATRIX.csv").write_text("hypothesis_id,hypothesis_description,supporting_evidence,contradicting_evidence,source_file,source_line,evidence_strength,confidence_level,alternative_explanation,missing_evidence,can_be_resolved_offline,recommended_next_action\nH1,target_region_unreachable,Repeated progress failures near goals 6-8,No map/costmap/path snapshot,capture/episode/benchmark.log,546;578;612;...,PLAUSIBLE_HYPOTHESIS,LOW,controller stall or collision restriction,goal-region costmap and path,NO,record local/global costmap and path\nH2,near goal but Goal Checker unmet,No goal yaw or final pose retained,None,capture/episode/frontier_explorer.log,46-57,PLAUSIBLE_HYPOTHESIS,LOW,progress failure before final checker,goal pose and checker tolerances,NO,record feedback/result and pose\nH3,controller local motion limitation,SimpleProgressChecker plus repeated Failed to make progress,No cmd_vel/pose trace,capture/episode/benchmark.log,191;546-1754,STRONGLY_SUPPORTED_INFERENCE,MEDIUM,collision monitor or local obstacle,cmd_vel and pose,NO,record cmd_vel/odom\nH4,Collision Monitor restriction,Approach/normal transitions observed,No evidence it caused first failure,capture/episode/benchmark.log,513-516;1755-1759,PLAUSIBLE_HYPOTHESIS,LOW,controller stall,collision monitor events and cmd_vel,NO,record collision monitor state\nH5,TF/localization anomaly,Shutdown-only extrapolation error,Readiness had TF pass,capture/episode/benchmark.log,1846,CONTRADICTED_FOR_RUNTIME_FAILURE,LOW,shutdown timing artifact,continuous tf,YES,do not attribute runtime failure without data\nH6,costmap mismatch,No retained snapshots,None,,NOT_VERIFIED,UNKNOWN,all costmap evidence,NO,record map/costmaps\nH7,recovery loop consumed wall time,Repeated progress failures followed by new controller goals and recoveries,No complete BT retry count,capture/episode/benchmark.log,546-1754,CONFIRMED_OBSERVATION,Higher-level abort behavior,complete BT trace,YES,keep bounded runtime\nH8,adjacent frontier reselection,Goals 6-8 coordinates are numerically near,No cluster IDs or map snapshots,capture/episode/frontier_explorer.log,43-54,PLAUSIBLE_HYPOTHESIS,LOW,independent frontiers,frontier metadata and map,YES,offline source review plus next capture\nH9,low RTF amplified wall time,Timeseries has sim/wall columns,No shared epoch alignment for dispatch events,capture/episode/metrics/episode_timeseries.csv,1-866,STRONGLY_SUPPORTED_INFERENCE,MEDIUM,algorithmic stall,aligned per-goal sim timestamps,YES,report RTF without causal claim\nH10,Nav2 configuration mismatch,MPPI/Simple checkers and collision monitor runtime records,None,capture/episode/benchmark.log,191-351,PLAUSIBLE_HYPOTHESIS,LOW,scene geometry,full runtime parameter dump,YES,audit frozen config\n")
    (out / "P01_NAVIGATION_FAILURE_DIAGNOSIS.md").write_text("""# P01 navigation failure diagnosis\n\nThe first direct, confirmed failure is repeated Nav2 `controller_server: Failed to make progress`, followed by controller optimizer reset and `follow_path` aborts. Dispatch 6, 7 and 8 are each followed by repeated progress failures; 6 and 7 end status 6/error 105, while 8 is canceled by the externally triggered Stop. The retained logs show controller re-entry and recovery actions, but no complete BT trace.\n\nThe robot did accumulate odometry distance (the retained metric is cumulative mileage), so the evidence does not prove zero motion. It also lacks x/y/yaw samples, so it cannot prove net progress, oscillation, goal position error, or a physical blockage. Dispatch 6 is numerically close to its goal only in the goal coordinates emitted by Explorer; no final pose or goal yaw was retained.\n\nThe late collision-monitor approach/normal messages and shutdown-only TF extrapolation are separate observations. The TF error occurs during shutdown and is not evidence that TF caused the earlier failures. Low real-time factor can explain why recovery cycles consumed the wall-clock budget, but not by itself why progress failed.\n\nRoot physical cause remains `NOT_VERIFIED`. No Nav2 or Explorer parameter change is implemented in this diagnostic.\n""")
    json.dump({"schema": "tag_ch2_p01_oracle_cleanup_reinterpretation_v1", "historical_original_value": "UNCONFIRMED", "defect_source": "Original mode produced a common closure summary with decisions=[] and cleanup checked that file before SKIP_TAG_CH2", "fixed_semantics": "NOT_APPLICABLE", "other_cleanup_roles": "historically confirmed in process_cleanup_summary.txt", "historical_evidence_modified": False, "retest_required_for_history": False}, (out / "P01_ORACLE_CLEANUP_REINTERPRETATION.json").open("w"), indent=2)
    result = {"schema": "tag_ch2_p01_navigation_failure_diagnostic_result_v1", "status": "P01_NAVIGATION_FAILURE_DIAGNOSTIC_COMPLETE_PENDING_GPT_REVIEW", "dispatch_count": len(dispatches), "progress_failure_count": sum(x["event_type"] == "PROGRESS_FAILURE" for x in nav_events), "missing_evidence_count": len(missing), "root_physical_cause": "NOT_VERIFIED", "oracle_cleanup_fix": "IMPLEMENTED_NOT_YET_TESTED", "outputs": sorted(p.name for p in out.iterdir())}
    json.dump(result, (out / "P01_RESULT.json").open("w"), indent=2)


if __name__ == "__main__":
    main()
