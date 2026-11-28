#!/usr/bin/env python3
"""Small, production-used E1 deployment and process identity guards."""
import argparse
import hashlib
import json
import os
import signal
import sys
import time
from pathlib import Path


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def validate_manifest(path: Path, algorithm_sha: str, explorer_sha: str) -> dict:
    if not path.is_file():
        raise ValueError(f"missing deployment manifest: {path}")
    data = json.loads(path.read_text())
    required = (
        "algorithm_source_sha", "explorer_source_sha", "build_configuration",
        "expected_explorer_executable", "expected_tag_ch2_executable",
        "critical_artifacts",
    )
    missing = [key for key in required if key not in data]
    if missing:
        raise ValueError("manifest missing keys: " + ",".join(missing))
    if data["algorithm_source_sha"] != algorithm_sha:
        raise ValueError("algorithm source revision mismatch")
    if data["explorer_source_sha"] != explorer_sha:
        raise ValueError("explorer source revision mismatch")
    if data["build_configuration"] != "Debug":
        raise ValueError("deployment is not a Debug build")
    for item in data["critical_artifacts"]:
        artifact = Path(item["path"])
        if not artifact.is_file() or sha256_file(artifact) != item["sha256"]:
            raise ValueError(f"artifact identity mismatch: {artifact}")
    return data


def proc_start_ticks(pid: int) -> int:
    text = Path(f"/proc/{pid}/stat").read_text()
    # comm may contain spaces and parentheses; the final ')' terminates it.
    fields = text[text.rfind(")") + 2 :].split()
    return int(fields[19])  # field 22 in proc stat, relative to field 3


def proc_state(pid: int) -> str:
    text = Path(f"/proc/{pid}/stat").read_text()
    return text[text.rfind(")") + 2 :].split()[0]


def process_identity(pid: int) -> dict:
    path = Path(f"/proc/{pid}")
    return {
        "pid": pid,
        "start_ticks": proc_start_ticks(pid),
        "state": proc_state(pid),
        "exe": os.readlink(path / "exe"),
    }


def bounded_terminate(identity: dict, timeout_s: float = 3.0) -> bool:
    pid = int(identity["pid"])
    try:
        current = process_identity(pid)
    except (FileNotFoundError, ProcessLookupError):
        return True
    if current["start_ticks"] != int(identity["start_ticks"]):
        raise ValueError("PID identity changed; refusing to signal")
    os.kill(pid, signal.SIGTERM)
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        if not Path(f"/proc/{pid}").exists() or proc_state(pid) == "Z":
            return True
        time.sleep(0.02)
    if Path(f"/proc/{pid}").exists():
        os.kill(pid, signal.SIGKILL)
    return not Path(f"/proc/{pid}").exists() or proc_state(pid) == "Z"


def main() -> int:
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="command", required=True)
    manifest = sub.add_parser("validate-manifest")
    manifest.add_argument("path", type=Path)
    manifest.add_argument("--algorithm-sha", required=True)
    manifest.add_argument("--explorer-sha", required=True)
    process = sub.add_parser("process-test")
    process.add_argument("pid", type=int)
    args = parser.parse_args()
    try:
        if args.command == "validate-manifest":
            validate_manifest(args.path, args.algorithm_sha, args.explorer_sha)
            print("MANIFEST_VALID")
        else:
            identity = process_identity(args.pid)
            print(json.dumps(identity, sort_keys=True))
            if not bounded_terminate(identity):
                raise ValueError("bounded termination failed")
            print("PROCESS_TERMINATED")
        return 0
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"RUNTIME_GUARD_FAILED: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
