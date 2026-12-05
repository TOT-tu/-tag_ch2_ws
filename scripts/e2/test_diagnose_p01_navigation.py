#!/usr/bin/env python3
import csv
import json
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).parents[2]
TOOL = ROOT / "scripts/e2/diagnose_p01_navigation.py"


class DiagnoseP01Test(unittest.TestCase):
    def test_archived_p01_is_deterministic_and_explicitly_partial(self):
        evidence = Path("/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/bookstore_p01_original_pilot_20261205")
        if not evidence.is_dir():
            self.skipTest("P01 archive is not available")
        with tempfile.TemporaryDirectory() as d1, tempfile.TemporaryDirectory() as d2:
            for d in (d1, d2):
                subprocess.run(["python3", str(TOOL), "--evidence-root", str(evidence), "--output", d], check=True)
            a = json.loads((Path(d1) / "P01_RESULT.json").read_text())
            b = json.loads((Path(d2) / "P01_RESULT.json").read_text())
            self.assertEqual(a["dispatch_count"], 8)
            self.assertEqual(a["root_physical_cause"], "NOT_VERIFIED")
            self.assertEqual(a["progress_failure_count"], b["progress_failure_count"])
            with (Path(d1) / "P01_NAVIGATION_DISPATCH_SUMMARY.csv").open() as f:
                rows = list(csv.DictReader(f))
            self.assertEqual([r["dispatch_id"] for r in rows], [str(i) for i in range(1, 9)])
            self.assertEqual(rows[0]["terminal_status"], "4")
            self.assertEqual(rows[5]["terminal_status"], "6")
            self.assertEqual(rows[6]["terminal_status"], "6")
            self.assertEqual(rows[7]["terminal_status"], "5")
            self.assertEqual(rows[5]["goal_yaw"], "NOT_RECORDED")
            self.assertEqual(rows[5]["start_x"], "NOT_RECORDED")

    def test_missing_evidence_is_not_inferred(self):
        evidence = Path("/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/bookstore_p01_original_pilot_20261205")
        if not evidence.is_dir():
            self.skipTest("P01 archive is not available")
        with tempfile.TemporaryDirectory() as d:
            subprocess.run(["python3", str(TOOL), "--evidence-root", str(evidence), "--output", d], check=True)
            with (Path(d) / "P01_ODOMETRY_MOVEMENT_SEGMENTS.csv").open() as f:
                rows = list(csv.DictReader(f))
            self.assertTrue(rows)
            self.assertNotIn("robot_x", rows[0])
            inventory = json.loads((Path(d) / "P01_EVIDENCE_INVENTORY.json").read_text())
            self.assertTrue(any("/tf" in x["item"] for x in inventory["missing_evidence"]))


if __name__ == "__main__":
    unittest.main()
