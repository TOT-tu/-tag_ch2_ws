#!/usr/bin/env python3
"""Patch only Bookstore Gazebo spawn arguments in a disposable run container."""
import argparse
import hashlib
import json
import math
import os
import pathlib
import stat
import tempfile


def sha(data):
    return hashlib.sha256(data).hexdigest()


def prepare(start_name, config_path, launch_path, spawn_launch_path, world_path, output_path):
    config_bytes = config_path.read_bytes()
    cfg = json.loads(config_bytes)
    if start_name not in {"S0", "S1", "S2"}:
        raise ValueError("only frozen starts are authorized")
    start = cfg["starts"][start_name]
    expected = {
        launch_path: cfg["benchmark_launch_sha256"],
        spawn_launch_path: cfg["benchmark_spawn_launch_sha256"],
        world_path: cfg["benchmark_world_sha256"],
    }
    actual = {str(path): sha(path.read_bytes()) for path in expected}
    if any(actual[str(path)] != digest for path, digest in expected.items()):
        raise ValueError("BENCHMARK_SOURCE_IDENTITY_MISMATCH")
    numbers = [start[k] for k in ("world_x_m", "world_y_m", "world_z_m", "world_yaw_rad")]
    if any(not isinstance(v, (int, float)) or not math.isfinite(v) or abs(v) > 100
           for v in numbers):
        raise ValueError("invalid frozen spawn coordinates")
    source = launch_path.read_text()
    block = ('if [[ "${WORLD}" == "bookstore" ]]; then\n'
             '  SPAWN_X="1.23"\n'
             '  SPAWN_Y="6.35"\n'
             '  SPAWN_Z="0.11"\n'
             '  SPAWN_YAW="-3.10"\n'
             'fi')
    if source.count(block) != 1:
        raise ValueError("BENCHMARK_SPAWN_BLOCK_NOT_UNIQUE")
    replacement = ('if [[ "${WORLD}" == "bookstore" ]]; then\n'
                   f'  SPAWN_X="{numbers[0]:.17g}"\n'
                   f'  SPAWN_Y="{numbers[1]:.17g}"\n'
                   f'  SPAWN_Z="{numbers[2]:.17g}"\n'
                   f'  SPAWN_YAW="{numbers[3]:.17g}"\n'
                   'fi')
    # S0 is the benchmark's immutable default spawn; preserve its bytes.
    modified = source.encode() if start_name == "S0" else source.replace(block, replacement).encode()
    mode = stat.S_IMODE(launch_path.stat().st_mode)
    with tempfile.NamedTemporaryFile(dir=launch_path.parent, delete=False) as tmp:
        tmp.write(modified)
        tmp_path = pathlib.Path(tmp.name)
    tmp_path.chmod(mode)
    os.replace(tmp_path, launch_path)
    manifest = {
        "schema": "tag_ch2_bookstore_multistart_spawn_override_v1",
        "start_name": start_name,
        "start": start,
        "configuration_sha256": sha(config_bytes),
        "original_launch_sha256": actual[str(launch_path)],
        "patched_launch_sha256": sha(modified),
        "spawn_launch_sha256": actual[str(spawn_launch_path)],
        "world_sha256": actual[str(world_path)],
        "modified_fields": [] if start_name == "S0" else ["SPAWN_X", "SPAWN_Y", "SPAWN_Z", "SPAWN_YAW"],
        "spawn_override_applied": start_name != "S0",
        "benchmark_original_immutable": True,
    }
    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_text(json.dumps(manifest, indent=2) + "\n")
    return manifest


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--start", required=True)
    parser.add_argument("--config", required=True, type=pathlib.Path)
    parser.add_argument("--output", required=True, type=pathlib.Path)
    args = parser.parse_args()
    print(json.dumps(prepare(
        args.start, args.config,
        pathlib.Path("/opt/benchmark_ws/launch.sh"),
        pathlib.Path("/opt/benchmark_ws/install/bme_ros2_navigation/share/bme_ros2_navigation/launch/spawn_robot.launch.py"),
        pathlib.Path("/opt/benchmark_ws/simulation/worlds/bookstore/bookstore.world"),
        args.output), indent=2))


if __name__ == "__main__":
    main()
