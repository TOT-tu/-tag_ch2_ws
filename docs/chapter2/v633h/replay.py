"""Recompute the 87032 startup diagnostic without touching the run."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

here = Path(__file__).resolve().parent
episode = Path.home() / "TAG_CH2_V633F/runs/B1J_87032/episode"
source = episode / "persistent_lifecycle_gate_summary.json"
run = "CH2_FORMAL_FULL_PLANCOST_DA_DIRECTION_V1_S1_87032"
check = unittest.TestCase()
rows = [json.loads(line) for line in (here.parent / "v633g/persistent_lifecycle_gate.jsonl")
        .read_text().splitlines()]
check.assertEqual(json.loads(source.read_text())["rounds"], rows)
check.assertEqual(len(rows), 180)
check.assertTrue(all(r["passed"] is False and r["run_id"] == run for r in rows))
check.assertEqual(sum(sum(x["ok"] for x in r["responses"].values()) == 3 for r in rows), 169)
with tempfile.TemporaryDirectory() as tmp:
    target = Path(tmp) / "failure.json"
    subprocess.run([sys.executable, str(here.parents[2] / "scripts/e1/lifecycle_gate_result.py"),
                    "diagnose", str(source), "--run-id", run, "--output", str(target)], check=True)
    result = json.loads(target.read_text())
check.assertEqual(result["counts"], dict(incomplete=11, complete_non_active=169, all_active=0))
check.assertEqual(result["last_states"], {"/controller_server": 2, "/bt_navigator": 1, "/planner_server": 1})
check.assertEqual(result["last_manager_transition"]["line"], 219)
check.assertIn("Configuring smoother_server", result["last_manager_transition"]["text"])
check.assertEqual(result["change_state_send_timeouts"],
                  [dict(service="/smoother_server/change_state", line=223)])
check.assertEqual(result["root_cause"], "UNKNOWN")
print(json.dumps(result, indent=2))
