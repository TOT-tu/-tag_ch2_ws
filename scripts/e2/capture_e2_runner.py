#!/usr/bin/env python3
"""Persist the outer E2 invocation and its actual process status."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import time


def save(path, value):
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n")
    temporary.replace(path)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--run-id", required=True)
    parser.add_argument("--evidence-root", required=True, type=Path)
    parser.add_argument("--timeout-s", type=float, default=900)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    if not args.command or args.command[0] != "--" or len(args.command) < 2:
        parser.error("provide -- followed by the E2 command")
    command = args.command[1:]
    root = args.evidence_root
    root.mkdir(parents=True, exist_ok=False)
    outer = root / "outer_capture"
    outer.mkdir()
    stdout = outer / "runner_stdout.log"
    stderr = outer / "runner_stderr.log"
    save(outer / "invocation_manifest.json", {"run_id": args.run_id, "command": command, "timeout_s": args.timeout_s})
    started = time.time()
    status = {"schema": "tag_ch2_runner_exit_capture_v1", "run_id": args.run_id,
              "invocation_started": False, "start_wall_time": started, "end_wall_time": None,
              "outer_exit_code": None, "e2_exit_code": None, "runner_exit_code": None,
              "runner_exit_code_reason": "E1 is invoked through E2 timeout; no independent E1 status channel",
              "timeout_triggered": False, "stdout_file": str(stdout), "stderr_file": str(stderr)}
    process = None
    with stdout.open("wb") as out, stderr.open("wb") as err:
        try:
            process = subprocess.Popen(command, stdout=out, stderr=err, start_new_session=True)
            status["invocation_started"] = True
            try:
                status["e2_exit_code"] = process.wait(timeout=args.timeout_s)
                status["outer_exit_code"] = status["e2_exit_code"]
            except subprocess.TimeoutExpired:
                status["timeout_triggered"] = True
                os.killpg(process.pid, 15)
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    os.killpg(process.pid, 9)
                    process.wait()
                status["e2_exit_code"] = process.returncode
                status["outer_exit_code"] = 124
        except OSError as error:
            status["outer_exit_code"] = 127
            status["error"] = str(error)
        finally:
            status["end_wall_time"] = time.time()
            save(outer / "runner_exit_status.json", status)
            files = {}
            for path in (stdout, stderr, root / "episode" / "runner_exit_diagnostics.jsonl",
                         root / "episode" / "runner_invocation_status.json",
                         root / "episode" / "benchmark.log", root / "episode" / "process_cleanup_summary.txt",
                         root / "episode" / "persistent_lifecycle_probe.jsonl",
                         root / "episode" / "persistent_probe_status.json",
                         root / "episode" / "persistent_probe_identity.json"):
                files[str(path.relative_to(root))] = (dict(sha256=hashlib.sha256(path.read_bytes()).hexdigest(), bytes=path.stat().st_size)
                                                      if path.is_file() else {"status": "NOT_PRODUCED"})
            save(root / "evidence_manifest.json", {"run_id": args.run_id, "files": files})
            status_path = root / "episode" / "runner_invocation_status.json"
            if status_path.is_file():
                try:
                    status["runner_exit_code"] = json.loads(status_path.read_text())["runner_exit_code"]
                    status["runner_exit_code_source"] = str(status_path.relative_to(root))
                    save(outer / "runner_exit_status.json", status)
                except (OSError, ValueError, KeyError):
                    pass
    return status["outer_exit_code"]


if __name__ == "__main__":
    raise SystemExit(main())
