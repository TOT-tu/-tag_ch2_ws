#!/usr/bin/env python3
import argparse
import hashlib
import json
from pathlib import Path


def digest(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


parser = argparse.ArgumentParser()
parser.add_argument("--algorithm-sha", required=True)
parser.add_argument("--explorer-sha", required=True)
parser.add_argument("--explorer-executable", required=True, type=Path)
parser.add_argument("--tag-ch2-executable", required=True, type=Path)
parser.add_argument("--explorer-library", action="append", default=[], type=Path)
parser.add_argument("--tag-ch2-library", action="append", default=[], type=Path)
parser.add_argument("--output", required=True, type=Path)
args = parser.parse_args()
if not args.explorer_library:
    raise SystemExit("at least one Explorer node library is required")
artifacts = [args.explorer_executable, args.tag_ch2_executable]
artifacts += args.explorer_library + args.tag_ch2_library
if any(not path.is_file() for path in artifacts):
    raise SystemExit("all deployment artifacts must exist")
payload = {
    "schema": "tag_ch2_e1_deployment_manifest_v1",
    "algorithm_source_sha": args.algorithm_sha,
    "explorer_source_sha": args.explorer_sha,
    "build_configuration": "Debug",
    "expected_explorer_executable": str(args.explorer_executable),
    "expected_tag_ch2_executable": str(args.tag_ch2_executable),
    "critical_artifacts": [
        {
            "path": str(path),
            "sha256": digest(path),
            "process_role": "explorer" if path == args.explorer_executable or path in args.explorer_library else "tag_ch2",
            "must_be_loaded": True,
            "required_revision": (
                args.explorer_sha if path in args.explorer_library
                else args.algorithm_sha if path == args.tag_ch2_executable or path in args.tag_ch2_library
                else None
            ),
        }
        for path in artifacts
    ],
}
args.output.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n")
