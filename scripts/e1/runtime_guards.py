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
    artifacts = data["critical_artifacts"]
    paths = [str(Path(item["path"]).resolve()) for item in artifacts]
    if len(paths) != len(set(paths)):
        raise ValueError("MANIFEST_DUPLICATE_ARTIFACT")
    expected_explorer = Path(data["expected_explorer_executable"])
    expected_tag = Path(data["expected_tag_ch2_executable"])
    if expected_explorer.name != "frontier_explorer" or expected_explorer.suffix in {".so", ".dylib", ".dll"}:
        raise ValueError("MANIFEST_ROLE_MISMATCH: Explorer executable is not frontier_explorer")
    if expected_explorer.parent.name != "frontier_exploration_ros2" or expected_explorer.parent.parent.name != "lib":
        raise ValueError("MANIFEST_ROLE_MISMATCH: Explorer launch executable layout mismatch")
    if not expected_explorer.is_file() or not os.access(expected_explorer, os.X_OK):
        raise ValueError("MANIFEST_ROLE_MISMATCH: Explorer executable is not executable")
    explorer_items = [item for item in artifacts if item.get("process_role") == "explorer"]
    if not any(Path(item["path"]).resolve() == expected_explorer.resolve() for item in explorer_items):
        raise ValueError("MANIFEST_ROLE_MISMATCH: Explorer executable missing from artifacts")
    explorer_libraries = [item for item in explorer_items if Path(item["path"]).resolve() != expected_explorer.resolve()]
    if not explorer_libraries:
        raise ValueError("MANIFEST_ROLE_MISMATCH: Explorer library missing")
    if any(Path(item["path"]).resolve() == expected_explorer.resolve() for item in explorer_libraries):
        raise ValueError("MANIFEST_ROLE_MISMATCH: Explorer executable equals library")
    if not expected_tag.is_file() or not os.access(expected_tag, os.X_OK):
        raise ValueError("MANIFEST_ROLE_MISMATCH: TAG_CH2 executable is not executable")
    for item in artifacts:
        artifact = Path(item["path"])
        if not artifact.is_file() or sha256_file(artifact) != item["sha256"]:
            raise ValueError(f"artifact identity mismatch: {artifact}")
        required_revision = item.get("required_revision")
        if required_revision and required_revision.encode() not in artifact.read_bytes():
            raise ValueError(f"embedded revision mismatch: {artifact}")
    return data


def proc_start_ticks(pid: int) -> int:
    text = Path(f"/proc/{pid}/stat").read_text()
    # comm may contain spaces and parentheses; the final ')' terminates it.
    fields = text[text.rfind(")") + 2 :].split()
    return int(fields[19])  # field 22 in proc stat, relative to field 3


def proc_state(pid: int) -> str:
    text = Path(f"/proc/{pid}/stat").read_text()
    return text[text.rfind(")") + 2 :].split()[0]


def process_identity(pid: int, process_group: bool = False) -> dict:
    path = Path(f"/proc/{pid}")
    identity = {
        "pid": pid,
        "start_ticks": proc_start_ticks(pid),
        "state": proc_state(pid),
        "exe": os.readlink(path / "exe"),
    }
    if process_group:
        identity["termination_scope"] = "process_group"
        identity["pgid"] = os.getpgid(pid)
    return identity


def processes_by_executable(basename: str) -> list[dict]:
    matches = []
    for entry in Path("/proc").iterdir():
        if not entry.name.isdigit():
            continue
        try:
            identity = process_identity(int(entry.name))
        except (FileNotFoundError, PermissionError, ProcessLookupError, OSError, ValueError):
            continue
        if Path(identity["exe"]).name == basename:
            matches.append(identity)
    return matches


def mapped_files(pid: int) -> set[str]:
    paths: set[str] = set()
    for line in Path(f"/proc/{pid}/maps").read_text().splitlines():
        fields = line.split(maxsplit=5)
        if len(fields) == 6 and fields[5].startswith("/"):
            try:
                paths.add(str(Path(fields[5]).resolve()))
            except OSError:
                paths.add(fields[5])
    return paths


def capture_project_process(basename: str, role: str, manifest: dict) -> dict:
    matches = processes_by_executable(basename)
    if len(matches) != 1:
        raise ValueError(
            f"expected one {basename} process, found {len(matches)}")
    identity = matches[0]
    expected_key = (
        "expected_explorer_executable" if role == "explorer" else
        "expected_tag_ch2_executable")
    expected = str(Path(manifest[expected_key]).resolve())
    if str(Path(identity["exe"]).resolve()) != expected:
        raise ValueError(
            f"{role} executable mismatch: expected={expected} actual={identity['exe']}")
    loaded = mapped_files(identity["pid"])
    for item in manifest["critical_artifacts"]:
        if item.get("process_role") != role or not item.get("must_be_loaded", False):
            continue
        artifact = str(Path(item["path"]).resolve())
        if artifact != expected and artifact not in loaded:
            raise ValueError(f"required {role} artifact is not loaded: {artifact}")
    identity["role"] = role
    identity["mapped_project_files"] = sorted(
        path for path in loaded if "frontier_exploration_ros2" in path or "tag_ch2" in path)
    return identity


def bounded_terminate(identity: dict, timeout_s: float = 3.0) -> bool:
    pid = int(identity["pid"])
    group_scope = identity.get("termination_scope") == "process_group"
    pgid = int(identity.get("pgid", 0))
    try:
        current = process_identity(pid)
    except (FileNotFoundError, ProcessLookupError):
        if not group_scope:
            return True
        current = None
    if current is not None and current["start_ticks"] != int(identity["start_ticks"]):
        raise ValueError("PID identity changed; refusing to signal")

    def alive() -> bool:
        if not group_scope:
            return Path(f"/proc/{pid}").exists() and proc_state(pid) != "Z"
        for entry in Path("/proc").iterdir():
            if not entry.name.isdigit():
                continue
            try:
                if os.getpgid(int(entry.name)) == pgid and proc_state(int(entry.name)) != "Z":
                    return True
            except (FileNotFoundError, ProcessLookupError, PermissionError, OSError, ValueError):
                continue
        return False

    def send(sig: signal.Signals) -> None:
        if group_scope:
            os.killpg(pgid, sig)
        else:
            os.kill(pid, sig)

    if not alive():
        return True
    send(signal.SIGINT)
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        if not alive():
            return True
        time.sleep(0.02)
    if alive():
        if not group_scope:
            current = process_identity(pid)
            if current["start_ticks"] != int(identity["start_ticks"]):
                raise ValueError("PID identity changed before SIGTERM; refusing to signal")
        send(signal.SIGTERM)
        term_deadline = time.monotonic() + min(timeout_s, 2.0)
        while time.monotonic() < term_deadline:
            if not alive():
                return True
            time.sleep(0.02)
    if alive():
        if not group_scope:
            current = process_identity(pid)
        if not group_scope and current["start_ticks"] != int(identity["start_ticks"]):
            raise ValueError("PID identity changed before SIGKILL; refusing to signal")
        send(signal.SIGKILL)
    return not alive()


def check_service_provider(
        name: str, expected_type: str, expected_node: str,
        timeout_s: float = 10.0) -> dict:
    import rclpy
    owns_context = not rclpy.ok()
    if owns_context:
        rclpy.init(args=None)
    node = rclpy.create_node("tag_ch2_e1_service_identity_guard")
    try:
        deadline = time.monotonic() + timeout_s
        last = "not observed"
        while time.monotonic() < deadline:
            count = node.count_services(name)
            graph_types = dict(node.get_service_names_and_types()).get(name, [])
            node_name = expected_node.rsplit("/", 1)[-1]
            namespace = expected_node[: -(len(node_name) + 1)] or "/"
            try:
                owned = dict(
                    node.get_service_names_and_types_by_node(node_name, namespace)).get(name, [])
            except Exception as error:
                owned = []
                last = f"owner lookup: {error}"
            if count == 1 and expected_type in graph_types and expected_type in owned:
                return {"name": name, "count": count, "type": expected_type, "node": expected_node}
            last = f"count={count} graph_types={graph_types} owner_types={owned}; {last}"
            rclpy.spin_once(node, timeout_sec=0.1)
        raise ValueError(f"service identity invalid after {timeout_s}s: {last}")
    finally:
        node.destroy_node()
        if owns_context:
            rclpy.shutdown()


def main() -> int:
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="command", required=True)
    manifest = sub.add_parser("validate-manifest")
    manifest.add_argument("path", type=Path)
    manifest.add_argument("--algorithm-sha", required=True)
    manifest.add_argument("--explorer-sha", required=True)
    process = sub.add_parser("process-test")
    process.add_argument("pid", type=int)
    capture = sub.add_parser("capture-process")
    capture.add_argument("--basename", required=True)
    capture.add_argument("--role", choices=("explorer", "tag_ch2"), required=True)
    capture.add_argument("--manifest", required=True, type=Path)
    capture.add_argument("--algorithm-sha", required=True)
    capture.add_argument("--explorer-sha", required=True)
    capture.add_argument("--output", required=True, type=Path)
    capture_pid = sub.add_parser("capture-pid")
    capture_pid.add_argument("pid", type=int)
    capture_pid.add_argument("--output", required=True, type=Path)
    capture_pid.add_argument("--process-group", action="store_true")
    terminate = sub.add_parser("terminate-identity")
    terminate.add_argument("path", type=Path)
    terminate.add_argument("--timeout", type=float, default=5.0)
    service = sub.add_parser("check-service")
    service.add_argument("--name", required=True)
    service.add_argument("--type", required=True)
    service.add_argument("--node", required=True)
    service.add_argument("--output", required=True, type=Path)
    service.add_argument("--timeout", type=float, default=10.0)
    args = parser.parse_args()
    try:
        if args.command == "validate-manifest":
            validate_manifest(args.path, args.algorithm_sha, args.explorer_sha)
            print("MANIFEST_VALID")
        elif args.command == "process-test":
            identity = process_identity(args.pid, args.process_group)
            print(json.dumps(identity, sort_keys=True))
            if not bounded_terminate(identity):
                raise ValueError("bounded termination failed")
            print("PROCESS_TERMINATED")
        elif args.command == "capture-process":
            manifest_data = validate_manifest(
                args.manifest, args.algorithm_sha, args.explorer_sha)
            identity = capture_project_process(args.basename, args.role, manifest_data)
            args.output.write_text(json.dumps(identity, indent=2, sort_keys=True) + "\n")
            print("PROCESS_IDENTITY_VALID")
        elif args.command == "capture-pid":
            identity = process_identity(args.pid, process_group=args.process_group)
            args.output.write_text(json.dumps(identity, indent=2, sort_keys=True) + "\n")
            print("PROCESS_IDENTITY_CAPTURED")
        elif args.command == "terminate-identity":
            identity = json.loads(args.path.read_text())
            if not bounded_terminate(identity, args.timeout):
                raise ValueError("bounded termination failed")
            print("PROCESS_TERMINATED")
        else:
            result = check_service_provider(
                args.name, args.type, args.node, args.timeout)
            args.output.write_text(json.dumps(result, indent=2, sort_keys=True) + "\n")
            print("SERVICE_IDENTITY_VALID")
        return 0
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"RUNTIME_GUARD_FAILED: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
