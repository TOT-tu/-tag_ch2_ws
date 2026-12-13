#!/usr/bin/env python3
"""Focused offline tests for the batch C1 scene and stop contract."""
from __future__ import annotations

import copy
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "scripts" / "experiment1"), str(ROOT / "scripts" / "c3")]

from experiment1_capture_chain import (  # noqa: E402
    BATCH_CONFIG_PATH,
    load_config,
    scene_preflight,
    validate_runtime_scene_identity,
)
from experiment1_real_runner import (  # noqa: E402
    _problem_path,
    build_delegated_c1_command,
)
from run_c4_1_c1_real_capture import (  # noqa: E402
    benchmark_launch_command,
    distinct_eligible_problem_records,
    experiment1_capture_stop_reason,
    build_parser,
)


class BatchC1CaptureTest(unittest.TestCase):
    def test_both_scene_preflights_and_corridor_identity_are_real_configured(self):
        config = load_config(BATCH_CONFIG_PATH)
        self.assertEqual(scene_preflight("bookstore", config)["status"], "PASS")
        corridor = scene_preflight("corridor", config)
        self.assertEqual(corridor["status"], "PASS")
        self.assertEqual(config["scenes"]["corridor"]["start_id"], "CORRIDOR_S0")
        self.assertEqual(config["scenes"]["corridor"]["start_pose"]["x"], -8.11)

        runtime = {
            "requested_scene": "corridor",
            "runtime_scene": "corridor",
            "start_id": "CORRIDOR_S0",
            "world_sha256": config["scenes"]["corridor"]["world_sha256"],
            "benchmark_launch_sha256": config["scenes"]["corridor"]["benchmark_launch_sha256"],
            "capture_configuration_id": config["configuration_id"],
            "configuration_family": config["configuration_family"],
        }
        self.assertEqual(validate_runtime_scene_identity("corridor", config, runtime)["status"], "PASS")
        bad = copy.deepcopy(runtime)
        bad["world_sha256"] = "0" * 64
        self.assertEqual(validate_runtime_scene_identity("corridor", config, bad)["status"], "FAIL")
        bad = copy.deepcopy(runtime)
        bad["requested_scene"] = "bookstore"
        self.assertEqual(validate_runtime_scene_identity("corridor", config, bad)["status"], "FAIL")

    def test_production_benchmark_command_forwards_both_scenes_and_legacy_default(self):
        script = Path("/opt/benchmark_ws/launch.sh")
        self.assertEqual(benchmark_launch_command(script, "corridor"), ["bash", str(script), "corridor"])
        self.assertEqual(benchmark_launch_command(script, "bookstore"), ["bash", str(script), "bookstore"])
        with self.assertRaises(ValueError):
            benchmark_launch_command(script, "unknown")
        self.assertEqual(build_parser().parse_args(["--self-test"]).scene, "bookstore")

    def test_experiment1_runner_forwards_scene_and_selection_protocol(self):
        config = load_config(BATCH_CONFIG_PATH)
        args = SimpleNamespace(
            config=BATCH_CONFIG_PATH,
            scene="corridor",
            run_id=12345,
            episode_id="batch-corridor-test",
            explorer_executable=Path("/bin/true"),
            control_executable=Path("/bin/true"),
            explorer_params_file=Path("/etc/hosts"),
            benchmark_launch_script=Path("/etc/hosts"),
        )
        command = build_delegated_c1_command(args, Path("/identity.json"), Path("/attempt"))
        self.assertEqual(command[command.index("--scene") + 1], "corridor")
        self.assertEqual(command[command.index("--selection-protocol-id") + 1],
                         config["selection"]["selection_policy"])

    def test_nested_container_event_path_maps_to_host_attempt_root(self):
        attempt = Path("/host-evidence/EP04/attempt")
        observed = "/episode/EP04/attempt/c1_export/problem_abc"
        self.assertEqual(
            _problem_path(attempt, observed),
            attempt / "c1_export/problem_abc",
        )
        self.assertEqual(
            _problem_path(attempt, "/episode/c1_export/problem_xyz"),
            attempt / "c1_export/problem_xyz",
        )

    def test_first_two_distinct_eligible_batches_stop_and_duplicates_do_not(self):
        records = [
            {"problem_id": "p1", "candidate_batch_id": "batch-1", "is_strict_target": True},
            {"problem_id": "p2", "candidate_batch_id": "batch-1", "is_strict_target": True},
            {"problem_id": "p3", "candidate_batch_id": "batch-2", "is_strict_target": True},
            {"problem_id": "p4", "candidate_batch_id": "batch-3", "is_strict_target": True},
        ]
        selected = distinct_eligible_problem_records(records)
        self.assertEqual([x["problem_id"] for x in selected], ["p1", "p3"])
        self.assertEqual(experiment1_capture_stop_reason(
            eligible_count=2, elapsed_s=4.0, exported_count=2, navigate_count=1),
            "TWO_DISTINCT_ELIGIBLE_PROBLEMS")
        self.assertIsNone(experiment1_capture_stop_reason(
            eligible_count=1, elapsed_s=4.0, exported_count=1, navigate_count=1))

    def test_boundaries_and_no_problem_are_classified_without_extra_sample(self):
        self.assertEqual(experiment1_capture_stop_reason(
            eligible_count=1, elapsed_s=90.0, exported_count=1, navigate_count=1),
            "CAPTURE_DEADLINE_REACHED")
        self.assertEqual(experiment1_capture_stop_reason(
            eligible_count=0, elapsed_s=10.0, exported_count=3, navigate_count=0),
            "C1_EXPORT_LIMIT_REACHED")
        self.assertEqual(experiment1_capture_stop_reason(
            eligible_count=0, elapsed_s=10.0, exported_count=1, navigate_count=3),
            "NAVIGATE_GOAL_LIMIT_REACHED")


if __name__ == "__main__":
    unittest.main()
