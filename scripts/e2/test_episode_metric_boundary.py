#!/usr/bin/env python3
import json
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/e2"))
from collect_episode_metrics import EpisodeMetricAccumulator


def event(episode, seq, name, stamp, **extra):
    payload = {"schema": "tag_ch2_episode_boundary_event_v1", "episode_id": episode,
               "event_seq": seq, "event": name, "clock_domain": "ROS_SIM_TIME",
               "sim_time_ns": stamp * 1_000_000_000, "dispatch_id": None,
               "goal_uuid": None, "terminal_status": None}
    payload.update(extra)
    return json.dumps(payload)


class EpisodeBoundaryTests(unittest.TestCase):
    def complete(self):
        acc = EpisodeMetricAccumulator("PILOT-METRIC-TEST-01")
        acc.add_odom(9_000_000_000, 1.0, 0.0, "odom")
        acc.add_odom(10_000_000_000, 2.0, 0.0, "odom")
        acc.add_odom(110_000_000_000, 26.0, 0.0, "odom")
        acc.add_odom(135_000_000_000, 32.0, 0.0, "odom")
        self.assertTrue(acc.add_event_json(event("PILOT-METRIC-TEST-01", 1, "EXPLORATION_STARTED", 10)))
        self.assertTrue(acc.add_event_json(event("PILOT-METRIC-TEST-01", 2, "FRONTIER_EXHAUSTED", 110)))
        self.assertTrue(acc.add_event_json(event("PILOT-METRIC-TEST-01", 3, "RETURN_SUCCEEDED", 135,
                                                 dispatch_id=7, goal_uuid="abcd", terminal_status=4)))
        result = acc.interval_metrics()
        self.assertEqual(result["measurement_status"], "PASS")
        self.assertEqual(result["total_time_s"], 125.0)
        self.assertEqual(result["explore_distance_m"], 24.0)
        self.assertEqual(result["return_distance_m"], 6.0)

    def test_missing_start_and_wrong_episode_are_not_measured(self):
        acc = EpisodeMetricAccumulator("episode-a")
        acc.add_odom(10_000_000_000, 0, 0, "odom")
        acc.add_odom(11_000_000_000, 1, 0, "odom")
        self.assertFalse(acc.add_event_json(event("episode-b", 1, "FRONTIER_EXHAUSTED", 10)))
        self.assertEqual(acc.interval_metrics()["measurement_status"], "NOT_MEASURED")

    def test_duplicate_and_zero_timestamp_are_rejected(self):
        acc = EpisodeMetricAccumulator("e")
        self.assertFalse(acc.add_event_json(event("e", 1, "EXPLORATION_STARTED", 0)))
        self.assertTrue(acc.add_event_json(event("e", 1, "EXPLORATION_STARTED", 10)))
        self.assertFalse(acc.add_event_json(event("e", 1, "EXPLORATION_STARTED", 10)))

    def test_bracket_and_time_anomaly_are_bounded(self):
        acc = EpisodeMetricAccumulator("e", max_odom_bracket_gap_s=0.5, max_single_side_delta_s=0.25)
        acc.add_odom(1_000_000_000, 0, 0, "odom")
        acc.add_odom(2_000_000_000, 1, 0, "odom")
        acc.add_odom(1_500_000_000, 2, 0, "odom")
        self.assertEqual(len(acc.rejections), 1)
        acc.add_event_json(event("e", 1, "EXPLORATION_STARTED", 1.5))
        self.assertEqual(acc.interval_metrics()["measurement_status"], "NOT_MEASURED")


if __name__ == "__main__":
    unittest.main()
