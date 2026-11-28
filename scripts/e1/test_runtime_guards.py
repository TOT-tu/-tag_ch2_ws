#!/usr/bin/env python3
import json
import shutil
import subprocess
import tempfile
import time
import unittest
from pathlib import Path

from runtime_guards import (
    bounded_terminate,
    capture_project_process,
    process_identity,
    sha256_file,
    validate_manifest,
)


class RuntimeGuardTests(unittest.TestCase):
    def test_manifest_accepts_and_rejects_artifact_identity(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            artifact = root / "artifact"
            artifact.write_bytes(b"debug artifact")
            manifest = root / "manifest.json"
            manifest.write_text(json.dumps({
                "algorithm_source_sha": "a" * 40,
                "explorer_source_sha": "b" * 40,
                "build_configuration": "Debug",
                "expected_explorer_executable": "frontier_explorer",
                "expected_tag_ch2_executable": "tag_ch2_online_decision_node",
                "critical_artifacts": [{"path": str(artifact), "sha256": sha256_file(artifact)}],
            }))
            validate_manifest(manifest, "a" * 40, "b" * 40)
            artifact.write_bytes(b"tampered")
            with self.assertRaises(ValueError):
                validate_manifest(manifest, "a" * 40, "b" * 40)

    def test_process_identity_and_bounded_exit(self):
        child = subprocess.Popen(["sleep", "30"])
        try:
            identity = process_identity(child.pid)
            self.assertTrue(identity["exe"].endswith("/sleep"))
            self.assertTrue(bounded_terminate(identity, 0.5))
            self.assertIsNotNone(child.poll())
        finally:
            if child.poll() is None:
                child.kill()

    def test_embedded_revision_is_verified(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            artifact = root / "library.so"
            artifact.write_bytes(b"prefix revision-123 suffix")
            manifest = root / "manifest.json"
            payload = {
                "algorithm_source_sha": "a" * 40,
                "explorer_source_sha": "b" * 40,
                "build_configuration": "Debug",
                "expected_explorer_executable": "/bin/true",
                "expected_tag_ch2_executable": "/bin/true",
                "critical_artifacts": [{
                    "path": str(artifact),
                    "sha256": sha256_file(artifact),
                    "required_revision": "revision-123",
                }],
            }
            manifest.write_text(json.dumps(payload))
            validate_manifest(manifest, "a" * 40, "b" * 40)
            payload["critical_artifacts"][0]["required_revision"] = "wrong"
            manifest.write_text(json.dumps(payload))
            with self.assertRaisesRegex(ValueError, "embedded revision mismatch"):
                validate_manifest(manifest, "a" * 40, "b" * 40)

    def test_capture_process_requires_unique_expected_executable(self):
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / "tag_ch2_guard_test_sleep_unique"
            shutil.copy2("/bin/sleep", executable)
            child = subprocess.Popen([str(executable), "30"])
            try:
                manifest = {
                    "expected_explorer_executable": str(executable),
                    "expected_tag_ch2_executable": str(executable),
                    "critical_artifacts": [],
                }
                captured = capture_project_process(executable.name, "tag_ch2", manifest)
                self.assertEqual(captured["pid"], child.pid)
                self.assertEqual(captured["role"], "tag_ch2")
                manifest["expected_tag_ch2_executable"] = "/bin/false"
                with self.assertRaisesRegex(ValueError, "executable mismatch"):
                    capture_project_process(executable.name, "tag_ch2", manifest)
            finally:
                if child.poll() is None:
                    child.terminate()
                    child.wait()


if __name__ == "__main__":
    unittest.main()
