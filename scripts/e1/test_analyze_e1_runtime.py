#!/usr/bin/env python3
import json
import tempfile
import unittest
from pathlib import Path

from analyze_e1_runtime import analyze


class RuntimeAnalysisTests(unittest.TestCase):
    @staticmethod
    def write_decision(root: Path, *, terminal_uuid: str = "abcd",
                       before: float = 1.0, after: float = 2.0) -> None:
        root.joinpath("frontier_explorer.log").write_text(
            "TAG_CH2 DECISION_ACCEPTED session=s batch=2 decision=3 opportunity=4 "
            "attempt=1 sequence_index=0 source_index=8 dispatch_id=9\n"
            "TAG_CH2 dispatch_id=9 NavigateToPose goal accepted goal_uuid=abcd\n"
            f"TAG_CH2 dispatch_id=9 NavigateToPose terminal_status=4 goal_uuid={terminal_uuid}\n")
        root.joinpath("decision_3.json").write_text(json.dumps({
            "session_id": "s", "batch_id": 2, "decision_id": 3,
            "status": 1, "reason": "DONE:FINAL", "selected_source_index": 8,
            "query_cleanup_confirmed": True,
        }))
        root.joinpath("decision_3_traces.json").write_text(json.dumps({
            "query_trace": [{"submitted": True, "original_b3_status": "SUCCESS",
                              "admission_kind": "B3_CURRENT", "admission_accepted": True},
                            {"submitted": False, "original_b3_status": "NOT_RUN",
                              "admission_kind": "NO_RESULT", "admission_accepted": False,
                              "stop_or_failure_reason": "currency is not CURRENT"}],
            "cost_update_trace": [{"cost_before": before, "cost_after": after}],
            "final_adopted_dp_matrix_kind": "WORKING",
            "final_adopted_dp_matrix_revision": 1,
            "final_adopted_dp_matrix_digest": "digest",
        }))

    def test_strict_refined_closure_requires_matching_uuid_and_real_update(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            self.write_decision(root)
            summary = analyze(root)
            decision = summary["decisions"][0]
            self.assertTrue(decision["strict_navigation_closure"])
            self.assertTrue(decision["refined_navigation_closure"])
            self.assertEqual(decision["planner_pre_submit_rejection_count"], 1)
            self.assertEqual(decision["trusted_planning_result_count"], 1)
            self.assertEqual(summary["statistics"]["longest_consecutive_strict_successes"], 1)

    def test_mismatched_terminal_uuid_is_not_a_strict_closure(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            self.write_decision(root, terminal_uuid="ffff")
            decision = analyze(root)["decisions"][0]
            self.assertFalse(decision["strict_navigation_closure"])
            self.assertFalse(decision["refined_navigation_closure"])

    def test_unchanged_cost_is_not_a_refined_closure(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            self.write_decision(root, before=1.0, after=1.0)
            decision = analyze(root)["decisions"][0]
            self.assertTrue(decision["strict_navigation_closure"])
            self.assertFalse(decision["refined_navigation_closure"])

    def test_decision_identity_mismatch_is_not_a_strict_closure(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            self.write_decision(root)
            decision_file = root / "decision_3.json"
            payload = json.loads(decision_file.read_text())
            payload["batch_id"] = 99
            decision_file.write_text(json.dumps(payload))
            decision = analyze(root)["decisions"][0]
            self.assertFalse(decision["strict_navigation_closure"])

    def test_revoked_update_is_not_a_refined_closure(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            self.write_decision(root)
            trace = json.loads((root / "decision_3_traces.json").read_text())
            trace["revocation_trace"] = [{"status": "REVOKED", "revoked": True}]
            (root / "decision_3_traces.json").write_text(json.dumps(trace))
            decision = analyze(root)["decisions"][0]
            self.assertTrue(decision["strict_navigation_closure"])
            self.assertFalse(decision["refined_navigation_closure"])

    def test_final_freeze_mismatch_is_not_a_refined_closure(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            self.write_decision(root)
            trace = json.loads((root / "decision_3_traces.json").read_text())
            trace["query_trace"][0]["freeze_id"] = 1
            trace["final_freeze_id"] = 99
            (root / "decision_3_traces.json").write_text(json.dumps(trace))
            decision = analyze(root)["decisions"][0]
            self.assertTrue(decision["strict_navigation_closure"])
            self.assertFalse(decision["refined_navigation_closure"])


if __name__ == "__main__":
    unittest.main()
