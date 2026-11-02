#!/usr/bin/env python3
"""Read-only tree inventory; write only audit manifests and review diffs."""
import argparse
import csv
import difflib
import hashlib
import json
import os
from pathlib import Path
import stat

EXCLUDED = {".git", "build", "install", "log", "logs", "__pycache__", ".pytest_cache"}


def file_hash(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def inventory(root):
    files = {}
    excluded = []
    directories = []
    for current, dirs, names in os.walk(root, followlinks=False):
        for name in list(dirs):
            path = Path(current) / name
            relative = path.relative_to(root).as_posix()
            if name in EXCLUDED:
                excluded.append(relative)
                dirs.remove(name)
            elif path.is_symlink():
                names.append(name)
                dirs.remove(name)
            else:
                directories.append(relative)
        for name in names:
            path = Path(current) / name
            relative = path.relative_to(root).as_posix()
            if name in EXCLUDED:
                excluded.append(relative)
                continue
            mode = path.lstat().st_mode
            if stat.S_ISLNK(mode):
                target = os.readlink(path)
                files[relative] = {"kind": "symlink", "sha256": hashlib.sha256(
                    os.fsencode(target)).hexdigest(), "target": target}
            elif stat.S_ISREG(mode):
                files[relative] = {"kind": "regular", "sha256": file_hash(path), "size": path.stat().st_size,
                    "executable": bool(mode & 0o111)}
            else:
                raise RuntimeError("unexpected non-source special file " + str(path))
    return {"root": str(root), "files": dict(sorted(files.items())),
            "excluded": sorted(excluded), "directories": sorted(directories)}


def text_diff(a_root, b_root, path, a, b):
    def content(root, item):
        if item is None:
            return []
        if item["kind"] == "symlink":
            return [item["target"] + "\n"]
        return (root / path).read_text(encoding="utf-8").splitlines(keepends=True)
    try:
        return "".join(difflib.unified_diff(
            content(a_root, a), content(b_root, b),
            fromfile="A/" + path if a else "/dev/null",
            tofile="B/" + path if b else "/dev/null"))
    except UnicodeDecodeError:
        return "Binary content differs: " + path + "\n"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("a", type=Path)
    parser.add_argument("b", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    a, b = inventory(args.a), inventory(args.b)
    args.output.mkdir(parents=True, exist_ok=True)
    for name, inv in (("A", a), ("B", b)):
        (args.output / (name + "_manifest.json")).write_text(json.dumps(inv, indent=2) + "\n")
        with (args.output / (name + "_SHA256SUMS")).open("w") as stream:
            for path, item in inv["files"].items():
                if item["kind"] == "regular":
                    stream.write(item["sha256"] + "  " + path + "\n")
    only_a = sorted(a["files"].keys() - b["files"].keys())
    only_b = sorted(b["files"].keys() - a["files"].keys())
    different = []
    executable_differences = []
    for path in sorted(a["files"].keys() & b["files"].keys()):
        av, bv = a["files"][path], b["files"][path]
        if (av["kind"], av["sha256"]) != (bv["kind"], bv["sha256"]):
            different.append(path)
        if av.get("executable") != bv.get("executable"):
            executable_differences.append(path)
    result = {"A": str(args.a), "B": str(args.b), "A_count": len(a["files"]),
              "B_count": len(b["files"]), "only_A": only_a, "only_B": only_b,
              "content_different": different, "executable_different": executable_differences,
              "directory_only_A": sorted(set(a["directories"]) - set(b["directories"])),
              "directory_only_B": sorted(set(b["directories"]) - set(a["directories"])),
              "excluded_A": a["excluded"], "excluded_B": b["excluded"]}
    (args.output / "comparison.json").write_text(json.dumps(result, indent=2) + "\n")
    with (args.output / "differences.csv").open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["relative_path", "status", "A_sha256", "B_sha256"])
        for status_name, paths in (("ONLY_A", only_a), ("ONLY_B", only_b),
                                   ("CONTENT_DIFFERENT", different)):
            for path in paths:
                writer.writerow([path, status_name, a["files"].get(path, {}).get("sha256", ""),
                                 b["files"].get(path, {}).get("sha256", "")])
    with (args.output / "content.diff").open("w") as stream:
        for path in sorted(set(only_a + only_b + different)):
            stream.write(text_diff(args.a, args.b, path, a["files"].get(path), b["files"].get(path)))
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
