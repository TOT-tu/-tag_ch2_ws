#!/usr/bin/env python3
"""Bounded, host-side identity reservation for formal single-episode runs."""
from __future__ import annotations

import argparse
import json
import os
import re
import sys
import tempfile
from pathlib import Path

sys_path_root = Path(__file__).resolve().parents[2]
if str(sys_path_root) not in sys.path:
    sys.path.insert(0, str(sys_path_root))
from scripts.e2.multistart_contract import identity_contract_error, verify_episode_identity

DEFAULT_REGISTRY = Path("/home/robot/TAG_CH2_RUN_ID_REGISTRY.json")
HISTORY_ROOTS = (
    Path("/home/robot/TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_20261126_EP01_RUN3_ATTEMPT_02_200650"),
    Path("/home/robot/TAG_CH2_C4_3_SIMPLIFIED_PILOT_REMAINING_20261126"),
)
METADATA_NAMES = {"container_state.json", "real_execution_summary.json", "post_cleanup_verification.json", "command.txt"}
KNOWN_HISTORICAL_RUN_IDS = {"43001", "43002", "43020"}


def _historical_run_ids() -> dict[str, str]:
    found: dict[str, str] = {value: "historical TAG_CH2 C4-3 execution records" for value in KNOWN_HISTORICAL_RUN_IDS}
    for root in HISTORY_ROOTS:
        if not root.exists():
            continue
        for path in root.rglob("*"):
            if not path.is_file() or path.name not in METADATA_NAMES:
                continue
            try:
                text = path.read_text(encoding="utf-8", errors="ignore")
            except OSError:
                continue
            for value in re.findall(r"(?:--run-id[ =]|\"run_id\"\s*:\s*)'?([1-9][0-9]*)", text):
                found.setdefault(value, str(path))
    return found


def _load(path: Path) -> dict:
    if not path.exists():
        return {"schema": "tag_ch2_run_identity_registry_v1", "reservations": []}
    data = json.loads(path.read_text(encoding="utf-8"))
    if data.get("schema") != "tag_ch2_run_identity_registry_v1" or not isinstance(data.get("reservations"), list):
        raise ValueError("invalid run identity registry schema")
    return data


def _atomic_write(path: Path, data: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, tmp = tempfile.mkstemp(prefix=f".{path.name}.", dir=str(path.parent), text=True)
    try:
        with os.fdopen(fd, "w", encoding="utf-8") as stream:
            json.dump(data, stream, indent=2, sort_keys=True)
            stream.write("\n")
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(tmp, path)
    finally:
        if os.path.exists(tmp):
            os.unlink(tmp)


def reserve(run_id: str, episode_id: str, output: Path, registry: Path,
            identity: dict | None = None) -> dict:
    data = _load(registry)
    historical = _historical_run_ids()
    existing = {str(item.get("run_id")): item for item in data["reservations"]}
    for value, evidence in historical.items():
        existing.setdefault(value, {"run_id": int(value), "status": "HISTORICAL", "evidence": evidence})
    if run_id in existing:
        raise ValueError(f"RUN_ID_ALREADY_USED:{run_id}:{existing[run_id].get('evidence', 'registry')}")
    entry = {"run_id": int(run_id), "episode_id": episode_id,
             "output": str(output), "status": "RESERVED"}
    if identity is not None:
        if not verify_episode_identity(identity):
            raise ValueError("IDENTITY_DIGEST_INVALID")
        required = ("scene_id", "start_alias", "start_name", "start_pose_world",
                    "world_sha256", "start_config_sha256", "roi_definition_sha256",
                    "algorithm_id", "strategy", "repetition", "seed", "plan_key",
                    "run_id", "episode_id", "evidence_path")
        if any(key not in identity for key in required):
            raise ValueError("IDENTITY_FIELDS_MISSING")
        error = identity_contract_error(identity)
        if error:
            raise ValueError(error)
        if (identity["run_id"] != int(run_id) or identity["episode_id"] != episode_id or
                Path(identity["evidence_path"]).resolve() != output.resolve()):
            raise ValueError("IDENTITY_BINDING_MISMATCH")
        if any(item.get("plan_key") == identity["plan_key"] for item in existing.values()):
            raise ValueError(f"PLAN_KEY_ALREADY_USED:{identity['plan_key']}")
        entry.update({
            "identity_sha256": identity["identity_sha256"],
            "scene_id": identity["scene_id"],
            "start_alias": identity["start_alias"],
            "start_name": identity["start_name"],
            "plan_key": identity["plan_key"],
        })
    data["reservations"] = list(existing.values()) + [entry]
    _atomic_write(registry, data)
    return entry


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--run-id", required=True)
    parser.add_argument("--episode-id", required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--registry", type=Path, default=DEFAULT_REGISTRY)
    parser.add_argument("--identity-manifest", type=Path)
    args = parser.parse_args()
    if not re.fullmatch(r"[1-9][0-9]*", args.run_id):
        parser.error("run-id must be a positive integer")
    try:
        identity = (json.loads(args.identity_manifest.read_text(encoding="utf-8"))
                    if args.identity_manifest else None)
        entry = reserve(args.run_id, args.episode_id, args.output, args.registry, identity)
    except (OSError, ValueError, json.JSONDecodeError) as exc:
        print(str(exc), flush=True)
        return 1
    print(json.dumps({"status": "RESERVED", "entry": entry}, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
