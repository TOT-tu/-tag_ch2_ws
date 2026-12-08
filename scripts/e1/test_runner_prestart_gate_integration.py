#!/usr/bin/env python3
"""Exercise the production E1 gate fragment with a fake ROS gate binary.

The ROS readback itself is covered by the isolated ROS test; this test checks
the production shell ordering, audit persistence and START count behavior.
"""
import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path


SOURCE = Path(__file__).with_name("run_e1_online.sh").read_text()
START = SOURCE.index("write_prestart_gate_audit()")
END = SOURCE.index("count_frontier_nodes()", START)
FRAGMENT = SOURCE[START:END]


class RunnerPrestartGateIntegration(unittest.TestCase):
    def run_case(self, gate_rc):
        with tempfile.TemporaryDirectory(prefix="tag_ch2_runner_gate_") as directory:
            root = Path(directory)
            (root / "prestart_parameter_gate.py").write_text(
                "import json, pathlib, sys, time\n"
                "p=pathlib.Path(sys.argv[sys.argv.index('--output')+1])\n"
                "p.write_text(json.dumps({'readback_completed_monotonic_ns': time.monotonic_ns(), 'status': 'PASS' if %d == 0 else 'FAIL'}))\n"
                "raise SystemExit(%d)\n" % (gate_rc, gate_rc))
            script = root / "gate.sh"
            script.write_text(
                "#!/usr/bin/env bash\nset -euo pipefail\n"
                f"OUTPUT_DIRECTORY={str(root)!r}; mkdir -p \"$OUTPUT_DIRECTORY\"\n"
                "monotonic_ns(){ python3 -c 'import time; print(time.monotonic_ns())'; }\n"
                "RUN_ID=RUN-GATE; SOURCE_REVISION=$(printf 'a%%0.s' {1..40}); "
                "PARAMS_FILE=fake.yaml; SKIP_TAG_CH2=false\n"
                f"{FRAGMENT}\n"
                "start_count=0\ncontrol_request(){ start_count=$((start_count+1)); }\n"
                "if run_prestart_parameter_gate; then control_request START; else :; fi\n"
                "echo start_count=$start_count\n")
            script.chmod(0o755)
            result = subprocess.run([str(script)], cwd=root, capture_output=True, text=True)
            audit = json.loads((root / "prestart_start_gate_audit.json").read_text())
            return result, audit

    def test_pass_allows_exactly_one_start_after_audit(self):
        result, audit = self.run_case(0)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("start_count=1", result.stdout)
        self.assertTrue(audit["readback_preceded_start"])
        self.assertTrue(audit["start_authorized"])

    def test_failure_blocks_start_and_records_failed_gate(self):
        result, audit = self.run_case(1)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("start_count=0", result.stdout)
        self.assertEqual(audit["gate_status"], "FAIL")
        self.assertFalse(audit["start_authorized"])


if __name__ == "__main__":
    unittest.main(verbosity=2)
