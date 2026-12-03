#!/usr/bin/env python3
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


CAPTURE = Path(__file__).with_name("capture_e2_runner.py")


class CaptureTests(unittest.TestCase):
    def test_exit_and_streams(self):
        for code in (0, 37):
            with self.subTest(code=code), tempfile.TemporaryDirectory() as directory:
                root = Path(directory) / "run"
                process = subprocess.run([sys.executable, str(CAPTURE), "--run-id", "fixture",
                    "--evidence-root", str(root), "--", sys.executable, "-c",
                    f"import sys; print('OUT'); print('ERR', file=sys.stderr); sys.exit({code})"])
                result = json.loads((root / "outer_capture/runner_exit_status.json").read_text())
                self.assertEqual(process.returncode, code)
                self.assertEqual(result["e2_exit_code"], code)
                self.assertEqual((root / "outer_capture/runner_stdout.log").read_text().strip(), "OUT")
                self.assertEqual((root / "outer_capture/runner_stderr.log").read_text().strip(), "ERR")
                self.assertEqual(result["runner_exit_code"], None)

    def test_timeout(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / "run"
            process = subprocess.run([sys.executable, str(CAPTURE), "--run-id", "timeout",
                "--evidence-root", str(root), "--timeout-s", "0.1", "--",
                sys.executable, "-c", "import time; time.sleep(5)"])
            result = json.loads((root / "outer_capture/runner_exit_status.json").read_text())
            self.assertEqual(process.returncode, 124)
            self.assertTrue(result["timeout_triggered"])
            self.assertNotEqual(result["e2_exit_code"], 124)

    def test_run_ids_are_isolated_and_missing_runtime_files_are_explicit(self):
        with tempfile.TemporaryDirectory() as directory:
            roots = []
            for run_id in ("run-a", "run-b"):
                root = Path(directory) / run_id
                roots.append(root)
                process = subprocess.run([sys.executable, str(CAPTURE), "--run-id", run_id,
                    "--evidence-root", str(root), "--", sys.executable, "-c", f"print({run_id!r})"])
                self.assertEqual(process.returncode, 0)
            first = json.loads((roots[0] / "evidence_manifest.json").read_text())
            second = json.loads((roots[1] / "evidence_manifest.json").read_text())
            self.assertEqual(first["run_id"], "run-a")
            self.assertEqual(second["run_id"], "run-b")
            self.assertEqual(first["files"]["episode/benchmark.log"]["status"], "NOT_PRODUCED")
            self.assertNotEqual(first["files"]["outer_capture/runner_stdout.log"]["sha256"],
                                second["files"]["outer_capture/runner_stdout.log"]["sha256"])


if __name__ == "__main__":
    unittest.main()
