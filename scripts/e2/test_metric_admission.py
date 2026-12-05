#!/usr/bin/env python3
import json
import tempfile
import unittest
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/e2"))
from finalize_episode_metrics import finalize_episode


class MetricAdmissionTests(unittest.TestCase):
    def fixture(self, *, uuid="a" * 32, dispatch=7, runner=0, cleanup=True, raw_events=True):
        root = Path(tempfile.mkdtemp(prefix="tag_ch2_metric_admission_")); (root / "metrics").mkdir()
        episode = "PILOT-METRIC-ADMISSION-TEST-01"
        (root / "episode_request.json").write_text(json.dumps({"episode_id": episode, "algorithm_id": "TWO_STAGE_OURS_ONLINE"}))
        (root / "frontier_explorer.log").write_text(
            'CONTROL_STATE {"state":"running","reason":"start"}\n'
            "No more frontiers found\nExploration finished, returning to start pose\n"
            f"dispatch_id={dispatch} NavigateToPose goal accepted goal_uuid={uuid}\n"
            "Return-to-start goal accepted\nReturned to start pose\n"
            f"dispatch_id={dispatch} NavigateToPose terminal_status=4 goal_uuid={uuid}\n")
        metrics = {"episode_id": episode, "time_measurement_status": "PASS", "distance_measurement_status": "PASS",
                   "return_goal_uuid": uuid, "return_dispatch_id": dispatch, "return_terminal_status": 4,
                   "total_time_s": 125.0, "total_distance_m": 30.0}
        (root / "metrics/episode_interval_metrics.json").write_text(json.dumps(metrics))
        events = [
            {"schema":"tag_ch2_episode_boundary_event_v1","episode_id":episode,"event_seq":1,"event":"EXPLORATION_STARTED","clock_domain":"ROS_SIM_TIME","sim_time_ns":10_000_000_000},
            {"schema":"tag_ch2_episode_boundary_event_v1","episode_id":episode,"event_seq":2,"event":"FRONTIER_EXHAUSTED","clock_domain":"ROS_SIM_TIME","sim_time_ns":110_000_000_000},
            {"schema":"tag_ch2_episode_boundary_event_v1","episode_id":episode,"event_seq":3,"event":"RETURN_SUCCEEDED","clock_domain":"ROS_SIM_TIME","sim_time_ns":135_000_000_000,"goal_uuid":uuid,"dispatch_id":dispatch,"terminal_status":4},
        ]
        (root / "metrics/episode_boundary_events.jsonl").write_text(''.join(json.dumps(e) + "\n" for e in events) if raw_events else "{}\n")
        metrics["source_event_ids"] = [f"{episode}:{i}" for i in (1, 2, 3)]
        (root / "metrics/episode_interval_metrics.json").write_text(json.dumps(metrics))
        associations = [{"event_id": f"{episode}:{i}", "event": name, "association_status": "PASS"}
                        for i, name in ((1, "EXPLORATION_STARTED"), (2, "FRONTIER_EXHAUSTED"), (3, "RETURN_SUCCEEDED"))]
        metrics["associations"] = associations
        (root / "metrics/episode_boundary_associations.json").write_text(json.dumps(associations) + "\n")
        (root / "metrics/collector_status.json").write_text(json.dumps({"status": "PASS", "shutdown_observed": True}))
        (root / "runner_invocation_status.json").write_text(json.dumps({"runner_exit_code": runner}))
        if cleanup:
            (root / "process_cleanup_summary.txt").write_text(
                "application_stop=CONFIRMED\nexplorer_stop_exit=0\nstart_request_state=SENT_CONFIRMED\n"
                "oracle_cleanup=CONFIRMED\nPROCESS_TERMINATED\nPROCESS_TERMINATED\n")
        return root

    def test_complete_admission_uses_production_analyzer(self):
        root = self.fixture(); result = finalize_episode(root, root / "metrics/episode_metric_admission.json")
        self.assertEqual(result["metric_admission_status"], "PASS")
        self.assertEqual(result["return_identity_crosscheck"]["status"], "PASS")

    def test_uuid_mismatch_is_not_admitted(self):
        root = self.fixture(uuid="a" * 32)
        metrics = json.loads((root / "metrics/episode_interval_metrics.json").read_text()); metrics["return_goal_uuid"] = "b" * 32
        (root / "metrics/episode_interval_metrics.json").write_text(json.dumps(metrics))
        result = finalize_episode(root, root / "out.json")
        self.assertEqual(result["metric_admission_status"], "NOT_ADMITTED")

    def test_runner_failure_is_preserved(self):
        root = self.fixture(runner=17); result = finalize_episode(root, root / "out.json")
        self.assertEqual(result["runner_exit_code"], 17); self.assertEqual(result["metric_admission_status"], "NOT_ADMITTED")

    def test_raw_events_are_required(self):
        root = self.fixture(raw_events=False); result = finalize_episode(root, root / "out.json")
        self.assertEqual(result["metric_admission_status"], "NOT_ADMITTED")

    def test_missing_runner_exit_is_rejected(self):
        root = self.fixture(); (root / "runner_invocation_status.json").unlink()
        result = finalize_episode(root, root / "out.json")
        self.assertIn("RUNNER_EXIT_STATUS_MISSING", result["rejection_reasons"])

    def test_cleanup_pass_word_is_not_sufficient(self):
        root = self.fixture(); (root / "process_cleanup_summary.txt").write_text("unrelated PASS text\n")
        result = finalize_episode(root, root / "out.json")
        self.assertEqual(result["metric_admission_status"], "NOT_ADMITTED")

    def test_original_oracle_not_applicable(self):
        root = self.fixture(); request = json.loads((root / "episode_request.json").read_text()); request["algorithm_id"] = "ORIGINAL_MRTSP"
        (root / "episode_request.json").write_text(json.dumps(request))
        text = (root / "process_cleanup_summary.txt").read_text().replace("oracle_cleanup=CONFIRMED", "oracle_cleanup=NOT_APPLICABLE")
        (root / "process_cleanup_summary.txt").write_text(text)
        result = finalize_episode(root, root / "out.json")
        self.assertEqual(result["metric_admission_status"], "PASS")


if __name__ == "__main__": unittest.main()
