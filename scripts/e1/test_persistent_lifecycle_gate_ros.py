#!/usr/bin/env python3
"""Controlled Jazzy ROS test: real lifecycle GetState services drive the production gate."""
import argparse, os, signal, subprocess, sys, tempfile, time
from pathlib import Path

SERVICES = ("/planner_server/get_state", "/controller_server/get_state", "/bt_navigator/get_state")

def server(state):
    import rclpy
    from lifecycle_msgs.srv import GetState
    from rclpy.node import Node
    rclpy.init(); node = Node("controlled_lifecycle_server")
    def callback(_request, response):
        response.current_state.id = state
        response.current_state.label = {1: "unconfigured", 2: "inactive", 3: "active"}.get(state, "unknown")
        return response
    handles = [node.create_service(GetState, name, callback) for name in SERVICES]
    try:
        rclpy.spin(node)
    except Exception as exc:
        if type(exc).__name__ != "ExternalShutdownException":
            raise
    finally:
        for h in handles: node.destroy_service(h)
        node.destroy_node()
        if rclpy.ok(): rclpy.shutdown()

def run_case(state, expected):
    with tempfile.TemporaryDirectory(prefix="tag_ch2_gate_ros_") as d:
        server_proc = subprocess.Popen([sys.executable, __file__, "--server", str(state)])
        try:
            time.sleep(2.0)
            result = subprocess.run([sys.executable, "persistent_lifecycle_gate.py", "--run-id", "controlled", "--output", f"{d}/events.jsonl", "--summary", f"{d}/summary.json", "--initial-deadline-s", "8", "--final-deadline-s", "3", "--request-timeout-s", "0.8"], text=True)
            if result.returncode != expected: raise AssertionError(f"state={state} rc={result.returncode} expected={expected}")
        finally:
            server_proc.terminate(); server_proc.wait(timeout=5)

def main():
    p=argparse.ArgumentParser(); p.add_argument("--server", type=int); args=p.parse_args()
    if args.server is not None: return server(args.server)
    run_case(3, 0); run_case(2, 1)
    print("controlled ROS lifecycle gate test: PASS")
    return 0

if __name__ == "__main__": raise SystemExit(main())
