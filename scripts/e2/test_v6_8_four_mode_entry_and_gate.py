#!/usr/bin/env python3
"""V6.8 Work Package A tests (A1, A3, A4): 4-mode formal entry, dual-node strategy gate, and negative mutations."""
from __future__ import annotations

import json
import pathlib
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
EXPLORER = pathlib.Path("/home/robot/frontier_exploration_ros2")
WORLD = pathlib.Path("/home/robot/autonomous-exploration-demo-benchmark/simulation/worlds/bookstore/bookstore.world")

from scripts.e1.prestart_parameter_gate import compare_parameters, expected_parameters
from scripts.e2.validate_ch2_formal_bookstore import git_head, validate

FOUR_MODES = (
    ("full_plancost_dp", "FULL_PLANCOST_DP_V1"),
    ("full_plancost_da", "FULL_PLANCOST_DA_V1"),
    ("full_plancost_direction", "FULL_PLANCOST_DIRECTION_V1"),
    ("full_plancost_da_direction", "FULL_PLANCOST_DA_DIRECTION_V1"),
    ("full_plancost", "FULL_PLANCOST_DA_DIRECTION_V1"),
)


class TestV68FourModeEntryAndGate(unittest.TestCase):
    def test_a1_four_modes_and_alias_pass_wrapper_offline_preflight(self):
        for idx, (algo_cli, expected_id) in enumerate(FOUR_MODES, start=1):
            with tempfile.TemporaryDirectory(prefix=f"v68_a1_{algo_cli}_") as td:
                root = pathlib.Path(td)
                deploy = root / "deploy"
                deploy.mkdir()
                ev = root / "ev"
                reg = root / "reg.json"
                proc = subprocess.run(
                    [
                        "bash",
                        str(ROOT / "scripts/e2/run_ch2_formal_bookstore.sh"),
                        "--offline-preflight",
                        "--algorithm", algo_cli,
                        "--seed", "1",
                        "--candidate-gain-exponent", "0.0",
                        "--run-id", str(998000 + idx),
                        "--deployment", str(deploy),
                        "--evidence", str(ev),
                        "--identity-registry", str(reg),
                    ],
                    cwd=ROOT,
                    capture_output=True,
                    text=True,
                )
                self.assertEqual(proc.returncode, 0, f"{algo_cli}: {proc.stdout}\n{proc.stderr}")
                sg = json.loads((root / "ev.static_gate.json").read_text(encoding="utf-8"))
                self.assertEqual(sg["status"], "PASS_STATIC")
                self.assertEqual(sg["algorithm_id"], expected_id)
                self.assertEqual(sg["strategy"], expected_id)
                self.assertEqual(sg["expected_parameter_counts"]["/tag_ch2_online_decision_node"], 40)

    def test_a1_j_allows_half_and_pad_reject_nonzero_cge(self):
        algo_sha = git_head(ROOT)
        exp_sha = git_head(EXPLORER)
        # J allows 0.5
        for j_cli in ("full_plancost", "full_plancost_da_direction"):
            res = validate(ROOT, EXPLORER, WORLD, j_cli, "FULL_PLANCOST_DA_DIRECTION_V1",
                           algo_sha, exp_sha, "1", start_name="S0", candidate_gain_exponent=0.5)
            self.assertEqual(res["status"], "PASS_STATIC")
            self.assertAlmostEqual(float(res["candidate_gain_exponent"]), 0.5)
        # P/A/D reject 0.5
        for pad_cli, pad_id in (
            ("full_plancost_dp", "FULL_PLANCOST_DP_V1"),
            ("full_plancost_da", "FULL_PLANCOST_DA_V1"),
            ("full_plancost_direction", "FULL_PLANCOST_DIRECTION_V1"),
        ):
            with self.assertRaisesRegex(ValueError, "CANDIDATE_GAIN_EXPONENT_FULL_PLANCOST_ONLY"):
                validate(ROOT, EXPLORER, WORLD, pad_cli, pad_id,
                         algo_sha, exp_sha, "1", start_name="S0", candidate_gain_exponent=0.5)

    def test_a1_original_mrtsp_preserved(self):
        algo_sha = git_head(ROOT)
        exp_sha = git_head(EXPLORER)
        res = validate(ROOT, EXPLORER, WORLD, "original", "original_mrtsp",
                       algo_sha, exp_sha, "1", start_name="S0", candidate_gain_exponent=0.0)
        self.assertEqual(res["status"], "PASS_STATIC")
        self.assertEqual(res["algorithm_id"], "ORIGINAL_MRTSP")

    def test_a3_dual_node_strategy_mismatch_caught_when_explorer_correct_and_decision_node_uses_j(self):
        yaml_dp = ROOT / "scripts/e2/config/tag_ch2_online_explorer_full_plancost_dp.yaml"
        cfg = ROOT / "scripts/e2/e2_pilot_configuration.json"
        specs = expected_parameters(
            mode="FULL_PLANCOST_DP_V1",
            explorer_yaml=yaml_dp,
            e2_configuration=cfg,
            source_revision="f" * 40,
            run_id="V68_A3_MISMATCH",
            output_directory="/tmp/v68_a3",
            candidate_gain_exponent=0.0,
        )
        # Build exact matching actuals for both nodes
        ex_actual = {s.name: (s.ros_type, s.value) for s in specs["/frontier_explorer"]}
        dn_actual = {s.name: (s.ros_type, s.value) for s in specs["/tag_ch2_online_decision_node"]}
        self.assertIn("tag_ch2_selection_strategy", ex_actual)
        self.assertIn("tag_ch2_selection_strategy", dn_actual)

        # 1) Exact match passes
        self.assertTrue(all(r["status"] == "PASS" for r in compare_parameters(specs["/frontier_explorer"], ex_actual)))
        self.assertTrue(all(r["status"] == "PASS" for r in compare_parameters(specs["/tag_ch2_online_decision_node"], dn_actual)))

        # 2) Explorer correct (DP), Decision node mistakenly runs J (DA_DIRECTION) -> MUST FAIL!
        dn_wrong = dict(dn_actual)
        dn_wrong["tag_ch2_selection_strategy"] = ("string", "FULL_PLANCOST_DA_DIRECTION_V1")
        dn_res = compare_parameters(specs["/tag_ch2_online_decision_node"], dn_wrong)
        failed = [r for r in dn_res if r["status"] != "PASS"]
        self.assertEqual(len(failed), 1)
        self.assertEqual(failed[0]["name"], "tag_ch2_selection_strategy")

        # 3) Decision node missing tag_ch2_selection_strategy -> MUST FAIL!
        dn_missing = dict(dn_actual)
        dn_missing.pop("tag_ch2_selection_strategy")
        dn_res_miss = compare_parameters(specs["/tag_ch2_online_decision_node"], dn_missing)
        self.assertEqual([r["name"] for r in dn_res_miss if r["status"] != "PASS"], ["tag_ch2_selection_strategy"])

        # 4) Wrong type -> MUST FAIL!
        dn_bad_type = dict(dn_actual)
        dn_bad_type["tag_ch2_selection_strategy"] = ("int", 1)
        dn_res_type = compare_parameters(specs["/tag_ch2_online_decision_node"], dn_bad_type)
        self.assertEqual([r["name"] for r in dn_res_type if r["status"] != "PASS"], ["tag_ch2_selection_strategy"])

    def test_a3_unknown_suffix_and_strategy_mismatch_rejected(self):
        algo_sha = git_head(ROOT)
        exp_sha = git_head(EXPLORER)
        with self.assertRaisesRegex(ValueError, "ALGORITHM_INVALID"):
            validate(ROOT, EXPLORER, WORLD, "full_plancost_unknown", "FULL_PLANCOST_UNKNOWN_V1",
                     algo_sha, exp_sha, "1", start_name="S0")
        with self.assertRaisesRegex(ValueError, "ALGORITHM_STRATEGY_MISMATCH"):
            validate(ROOT, EXPLORER, WORLD, "full_plancost_dp", "FULL_PLANCOST_DA_DIRECTION_V1",
                     algo_sha, exp_sha, "1", start_name="S0")


if __name__ == "__main__":
    unittest.main(verbosity=2)
