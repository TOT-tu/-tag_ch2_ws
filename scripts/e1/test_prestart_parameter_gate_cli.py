#!/usr/bin/env python3
"""Subprocess-level checks for the three prestart gate CLI modes."""
import json
import pathlib
import subprocess
import tempfile
import time
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts/e1/prestart_parameter_gate.py"


def valid_original_readback(path: pathlib.Path) -> None:
    results = []
    for index in range(44):
        results.append({
            "name": f"parameter_{index}", "expected_type": "integer", "actual_type": "integer",
            "expected_value": index, "actual_value": index, "status": "PASS", "reason": "MATCH",
        })
    path.write_text(json.dumps({
        "schema": "tag_ch2_prestart_parameter_readback_v1",
        "run_id": "CLI-RUN", "algorithm_id": "ORIGINAL_MRTSP", "explorer_source_sha": "a" * 40,
        "status": "PASS", "all_required_parameters_verified": True,
        "all_required_parameter_results_present": True, "all_expected_names_present": True,
        "parameter_spec_count": 44, "parameter_results": {"/frontier_explorer": results},
        "readback_completed_monotonic_ns": time.monotonic_ns() - 1_000_000,
    }) + "\n")


class PrestartParameterGateCliTest(unittest.TestCase):
    def test_validate_readback_and_audit_are_distinct_cli_contracts(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            readback = root / "readback.json"
            audit = root / "audit.json"
            valid_original_readback(readback)
            base = ["python3", str(SCRIPT), "--mode", "ORIGINAL_MRTSP",
                    "--source-revision", "a" * 40, "--run-id", "CLI-RUN"]
            result = subprocess.run(base + ["--validate-readback", "--readback", str(readback),
                                             "--audit", str(audit), "--gate-exit-code", "0"],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = subprocess.run(base + ["--validate-audit", "--readback", str(readback),
                                             "--audit", str(audit)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_normal_mode_still_requires_normal_readback_inputs(self):
        result = subprocess.run([
            "python3", str(SCRIPT), "--mode", "ORIGINAL_MRTSP",
            "--source-revision", "a" * 40, "--run-id", "CLI-RUN",
        ], capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("NORMAL_READBACK_ARGUMENTS_REQUIRED", result.stderr)


if __name__ == "__main__":
    unittest.main(verbosity=2)
