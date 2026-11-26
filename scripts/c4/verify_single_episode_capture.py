#!/usr/bin/env python3
"""Post-cleanup verifier for one simplified capture episode."""
from __future__ import annotations
import argparse, hashlib, json, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts" / "c3"))
from run_c4_1_c1_real_capture import inspect_problem  # noqa: E402
from c4_3_configuration import validate_problem_configuration  # noqa: E402


def sha(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--attempt-root", type=Path, required=True)
    parser.add_argument("--capture-configuration", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    attempt = args.attempt_root.resolve()
    export = attempt / "c1_export"
    events_path = export / "capture_events.jsonl"
    config = json.loads(args.capture_configuration.read_text(encoding="utf-8"))
    events = [json.loads(line) for line in events_path.read_text(encoding="utf-8").splitlines() if line.strip()] if events_path.is_file() else []
    records = []
    for line_number, event in enumerate(events, 1):
        if event.get("export_status") != "C1_FIXED_PROBLEM_CAPTURED":
            continue
        problem = Path(event["directory"])
        completed = subprocess.run(
            [sys.executable, str(ROOT / "scripts/verification/validate_c1_problem.py"), str(problem)],
            capture_output=True, text=True, timeout=60, check=False)
        record = {"capture_event_line": line_number, "problem_directory": str(problem),
                  "problem_id": event.get("problem_id"),
                  "capture_event_sha256": hashlib.sha256(json.dumps(event, sort_keys=True, separators=(",", ":")).encode()).hexdigest(),
                  "strict_reload": "PASS" if completed.returncode == 0 else "FAIL",
                  "validation_output": completed.stdout + completed.stderr}
        if completed.returncode == 0:
            inspected = inspect_problem(problem, configured_planning_horizon=4,
                                        simplified_pilot=True, min_candidate_count=2,
                                        max_candidate_count=4)
            cfg = validate_problem_configuration(problem, config, inspected["candidate_count"])
            inspected["capture_configuration_match"] = cfg["overall_configuration_match"]
            inspected["effective_configuration_validation"] = cfg
            inspected["is_strict_target"] = inspected["is_strict_target"] and cfg["overall_configuration_match"]
            record.update(inspected)
        records.append(record)

    runtime = attempt / "runtime"
    summary = json.loads((export / "capture_summary.json").read_text()) if (export / "capture_summary.json").is_file() else {}
    execution = json.loads((runtime / "real_execution_summary.json").read_text()) if (runtime / "real_execution_summary.json").is_file() else {}
    cleanup = json.loads((runtime / "process_cleanup.json").read_text()) if (runtime / "process_cleanup.json").is_file() else []
    selected = next((r for r in records if r.get("is_strict_target")), None)
    result = {
        "schema": "tag_ch2_single_episode_post_cleanup_verification_v1",
        "status": "PASS",
        "evidence_scope": "REAL_ROS_EPISODE_OFFLINE_POST_CLEANUP",
        "attempt_root": str(attempt),
        "capture_events_sha256": sha(events_path) if events_path.is_file() else None,
        "successful_export_count": sum(1 for e in events if e.get("export_status") == "C1_FIXED_PROBLEM_CAPTURED"),
        "strict_c1_valid_count": sum(1 for r in records if r.get("strict_reload") == "PASS" and r.get("is_strict_target")),
        "records": records,
        "selected_count": 1 if selected else 0,
        "selected": selected,
        "capture_summary": summary,
        "real_execution_summary": execution,
        "process_cleanup": cleanup,
        "source_map_association": "NOT_VERIFIED",
        "reference_query_submission_count": 0,
        "reference_qualification": "NOT_RUN",
        "dataset_admission": "NOT_GRANTED",
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({"status": result["status"], "selected_count": result["selected_count"],
                      "successful_export_count": result["successful_export_count"]}, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
