#!/usr/bin/env python3
"""Offline G0 acceptance checks for the three-mode Bookstore Pilot contract."""
import argparse
import json
import re
import subprocess
import sys
import tempfile
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/e2"))
from e2_experiment_config import validate_config
from experiment_metrics import episode_interval_metrics


def check_yaml(path: Path):
    values = {}
    for line in path.read_text().splitlines():
        match = re.match(r"^\s{4}([A-Za-z0-9_]+):\s*(.+?)\s*$", line)
        if match:
            values[match.group(1)] = match.group(2)
    return values


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    checks = {}
    config = json.loads((ROOT / "scripts/e2/e2_pilot_configuration.json").read_text())
    validate_config(config)
    checks["CONFIGURATION_VALID"] = True
    checks["MODE_SEMANTICS_VERIFIED"] = (
        config["algorithms"]["ORIGINAL_MRTSP"]["query_budget"] is None and
        config["algorithms"]["HEURISTIC_DP_ONLINE"]["query_budget"] == 0 and
        config["algorithms"]["TWO_STAGE_OURS_ONLINE"]["query_budget"] == 3 and
        config["algorithms"]["TWO_STAGE_OURS_ONLINE"]["dp_budget"] == 32 and
        config["algorithms"]["TWO_STAGE_OURS_ONLINE"]["phase1_alpha"] == 0.4)
    original = check_yaml(ROOT / "scripts/e2/config/original_mrtsp_explorer.yaml")
    online = check_yaml(ROOT / "scripts/e2/config/tag_ch2_online_explorer.yaml")
    checks["FAIRNESS_CONTRACT_VERIFIED"] = all(
        original.get(k) == online.get(k) for k in
        ("use_sim_time", "autostart", "goal_preemption_enabled", "global_frame", "robot_base_frame"))
    checks["ORIGINAL_PRODUCTION_SEMANTICS"] = all(token in (ROOT / "scripts/e2/run_e2_experiment.sh").read_text()
                                                  for token in ("--skip-tag-ch2", "original_mrtsp"))
    checks["ENTRYPOINT_VERIFIED"] = all(token in (ROOT / "scripts/e2/run_e2_experiment.sh").read_text()
                                        for token in ("run_e1_online.sh", "--real-execution-authorized", "--lifecycle-gate-mode"))
    checks["RUNTIME_FINGERPRINT_GATE_VERIFIED"] = "--require-runtime-fingerprint" in (ROOT / "scripts/e2/capture_e2_runner.py").read_text()
    checks["METRIC_PROVENANCE_VERIFIED"] = (
        episode_interval_metrics({"start_sim_time": 1, "frontier_end_sim_time": 3,
                                  "return_success_sim_time": 5,
                                  "start_distance_m": 0, "frontier_end_distance_m": 2,
                                  "return_success_distance_m": 4}, [])["total_time_s"] == 4 and
        episode_interval_metrics({"start_sim_time": 1}, [])["total_time_s"] == "NOT_MEASURED")
    monitor_source = (ROOT / "scripts/e1/monitor_e1_runtime.py").read_text()
    checks["COMPLETION_CLASSIFICATION_VERIFIED"] = (
        "episode_complete" in monitor_source and "FRONTIER_EXHAUSTED" in monitor_source and
        "termination_confidence" in monitor_source)
    checks["COVERAGE_NOT_MEASURED_RULE"] = "COVERAGE_REFERENCE_NOT_VERIFIED" in (ROOT / "scripts/e2/experiment_metrics.py").read_text()
    checks["ZERO_QUERY_DP_SEMANTICS_VERIFIED"] = checks["MODE_SEMANTICS_VERIFIED"] and checks["ORIGINAL_PRODUCTION_SEMANTICS"]

    with tempfile.TemporaryDirectory() as directory:
        output = Path(directory) / "preflight"
        marker = Path(directory) / "child_started"
        fake_ros = Path(directory) / "fake_ros" / "rclpy"
        fake_ros.mkdir(parents=True)
        (fake_ros / "__init__.py").write_text("")
        (fake_ros / "utilities.py").write_text(
            "def get_rmw_implementation_identifier():\n"
            "    raise RuntimeError('controlled G0 RMW failure')\n")
        command = [sys.executable, str(ROOT / "scripts/e2/capture_e2_runner.py"),
                   "--run-id", "g0-fingerprint-failure", "--require-runtime-fingerprint",
                   "--evidence-root", str(output), "--", sys.executable, "-c",
                   f"from pathlib import Path; Path({str(marker)!r}).write_text('started')"]
        bad_env = os.environ.copy()
        bad_env["PYTHONPATH"] = str(fake_ros.parent) + os.pathsep + bad_env.get("PYTHONPATH", "")
        process = subprocess.run(command, text=True, capture_output=True, env=bad_env)
        checks["RMW_FAILURE_REJECTS_CAPTURE"] = process.returncode == 78 and not marker.exists()

        bad = Path(directory) / "bad-output"
        process = subprocess.run([str(ROOT / "scripts/e2/run_e2_experiment.sh"), "--preflight",
                                  "--algorithm-id", "ORIGINAL_MRTSP", "--episode-id", "bad",
                                  "--scene", "invalid", "--output", str(bad),
                                  "--configuration", str(ROOT / "scripts/e2/e2_pilot_configuration.json")],
                                 text=True, capture_output=True)
        checks["INVALID_CONFIGURATION_REJECTED"] = process.returncode != 0 and not bad.exists()

    checks["EVIDENCE_PERMISSION_VERIFIED"] = all(checks[k] for k in (
        "RUNTIME_FINGERPRINT_GATE_VERIFIED", "RMW_FAILURE_REJECTS_CAPTURE"))
    checks["ALL_REQUIRED_CHECKS_PASS"] = all(checks.values())
    result = {"schema": "tag_ch2_e2_bookstore_three_mode_pilot_g0_offline_v1",
              "PILOT_G0_OFFLINE_ACCEPTANCE": "PASS" if checks["ALL_REQUIRED_CHECKS_PASS"] else "FAIL",
              "checks": checks, "real_runtime_started": False, "action_submissions": 0,
              "source_sha": "CURRENT_WORKTREE"}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2, sort_keys=True) + "\n")
    print(json.dumps(result, sort_keys=True))
    return 0 if checks["ALL_REQUIRED_CHECKS_PASS"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
