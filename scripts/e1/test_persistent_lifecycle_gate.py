#!/usr/bin/env python3
import subprocess, sys, unittest
from persistent_lifecycle_gate import NODES, evaluate_round

class LifecycleGateTests(unittest.TestCase):
    def test_active_round_only(self):
        self.assertTrue(evaluate_round({n: {"ok": True, "state_id": 3} for n in NODES}))
        self.assertFalse(evaluate_round({n: {"ok": True, "state_id": 3} for n in NODES if n != "/planner_server"}))

    def test_inactive_and_timeout_rejected(self):
        row = {n: {"ok": True, "state_id": 3} for n in NODES}
        row["/planner_server"] = {"ok": True, "state_id": 2}
        self.assertFalse(evaluate_round(row))
        row["/planner_server"] = {"ok": False, "reason": "REQUEST_TIMEOUT"}
        self.assertFalse(evaluate_round(row))

    def test_no_cross_round_cache(self):
        first = {"/planner_server": {"ok": True, "state_id": 3}, "/controller_server": {"ok": False, "reason": "REQUEST_TIMEOUT"}, "/bt_navigator": {"ok": True, "state_id": 3}}
        second = {"/planner_server": {"ok": False, "reason": "SERVICE_NOT_AVAILABLE"}, "/controller_server": {"ok": True, "state_id": 3}, "/bt_navigator": {"ok": True, "state_id": 3}}
        self.assertFalse(evaluate_round(first)); self.assertFalse(evaluate_round(second))
        third = {n: {"ok": True, "state_id": 3} for n in NODES}
        self.assertTrue(evaluate_round(third))

    def test_production_self_test(self):
        result = subprocess.run([sys.executable, "persistent_lifecycle_gate.py", "--self-test"], text=True, capture_output=True)
        self.assertEqual(result.returncode, 0, result.stderr)

if __name__ == "__main__":
    unittest.main()
