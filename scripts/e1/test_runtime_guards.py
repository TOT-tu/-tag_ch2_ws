#!/usr/bin/env python3
import json
import subprocess
import tempfile
import time
import unittest
from pathlib import Path

from runtime_guards import bounded_terminate, process_identity, sha256_file, validate_manifest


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


if __name__ == "__main__":
    unittest.main()
