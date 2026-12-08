#!/usr/bin/env python3
"""Isolated ROS-domain test of the production parameter gate."""
import pathlib
import subprocess
import tempfile
import threading
import time
import unittest

import rclpy
from rclpy.executors import MultiThreadedExecutor
from rclpy.node import Node
from rclpy.parameter import Parameter

from prestart_parameter_gate import expected_parameters


ROOT = pathlib.Path(__file__).resolve().parents[2]
REVISION = "a" * 40


def node_from_specs(name, specs):
    values = {item.name: item.value for item in specs}
    overrides = [Parameter(key, value=value) for key, value in values.items()]
    return Node(name.lstrip("/"), namespace="/", parameter_overrides=overrides,
                allow_undeclared_parameters=True, automatically_declare_parameters_from_overrides=True)


class PrestartParameterGateRosTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        rclpy.init()
        cls.expected = expected_parameters(
            "HEURISTIC_DP_ONLINE",
            ROOT / "scripts/e2/config/tag_ch2_online_explorer_heuristic.yaml",
            ROOT / "scripts/e2/e2_pilot_configuration.json",
            REVISION, "ROS-GATE-1", "/tmp/ROS-GATE-1")
        cls.nodes = [node_from_specs("frontier_explorer", cls.expected["/frontier_explorer"]),
                     node_from_specs("tag_ch2_online_decision_node", cls.expected["/tag_ch2_online_decision_node"])]
        cls.executor = MultiThreadedExecutor()
        for node in cls.nodes:
            cls.executor.add_node(node)
        cls.thread = threading.Thread(target=cls.executor.spin, daemon=True)
        cls.thread.start()
        time.sleep(1.0)

    @classmethod
    def tearDownClass(cls):
        cls.executor.shutdown()
        cls.thread.join(timeout=5)
        for node in cls.nodes:
            node.destroy_node()
        rclpy.shutdown()

    def run_gate(self, mode):
        with tempfile.TemporaryDirectory(prefix="tag_ch2_prestart_ros_gate_") as directory:
            output_path = pathlib.Path(directory) / "readback.json"
            result = subprocess.run([
                "python3", str(ROOT / "scripts/e1/prestart_parameter_gate.py"),
                "--mode", mode,
                "--explorer-yaml", str(ROOT / "scripts/e2/config" / "tag_ch2_online_explorer_heuristic.yaml"),
                "--e2-configuration", str(ROOT / "scripts/e2/e2_pilot_configuration.json"),
                "--source-revision", REVISION, "--run-id", "ROS-GATE-1",
                "--output-directory", "/tmp/ROS-GATE-1", "--output", str(output_path),
                "--timeout-s", "5"], capture_output=True, text=True,
                env={**__import__("os").environ, "ROS_DOMAIN_ID": __import__("os").environ.get("ROS_DOMAIN_ID", "247")})
            result.readback = output_path.read_text()
            return result

    def test_heuristic_formal_ros_readback_passes(self):
        result = self.run_gate("HEURISTIC_DP_ONLINE")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr + result.readback)

    def test_original_does_not_require_online_node(self):
        result = self.run_gate("ORIGINAL_MRTSP")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr + result.readback)


if __name__ == "__main__":
    unittest.main(verbosity=2)
