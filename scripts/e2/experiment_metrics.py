#!/usr/bin/env python3
"""Deterministic, offline experiment metrics used by the E2 runner."""
from __future__ import annotations
import csv, math
from pathlib import Path

def _world(info: dict, x: int, y: int) -> tuple[float, float]:
    origin = info.get("origin", {}); yaw = float(origin.get("yaw", 0.0)); c, s = math.cos(yaw), math.sin(yaw)
    r = float(info["resolution"]); ox, oy = float(origin.get("x", 0.0)), float(origin.get("y", 0.0))
    return ox + c * ((x + .5) * r) - s * ((y + .5) * r), oy + s * ((x + .5) * r) + c * ((y + .5) * r)

def coverage_percent(reference: dict, current: dict, occupied_threshold: int = 65) -> dict:
    """Compute known/reference coverage with a fixed reference denominator."""
    ri, ci = reference["info"], current["info"]; rw, rh = int(ri["width"]), int(ri["height"])
    cw, ch = int(ci["width"]), int(ci["height"]); ref, cur = reference["data"], current["data"]
    denominator = known = 0
    yaw = float(ci.get("origin", {}).get("yaw", 0.0)); ox = float(ci.get("origin", {}).get("x", 0.0)); oy = float(ci.get("origin", {}).get("y", 0.0)); r = float(ci["resolution"])
    c, s = math.cos(yaw), math.sin(yaw)
    for y in range(rh):
        for x in range(rw):
            if not (0 <= int(ref[y * rw + x]) < occupied_threshold): continue
            denominator += 1; wx, wy = _world(ri, x, y); dx, dy = wx - ox, wy - oy
            gx, gy = (c * dx + s * dy) / r - .5, (-s * dx + c * dy) / r - .5
            ix, iy = math.floor(gx + .5), math.floor(gy + .5)
            if 0 <= ix < cw and 0 <= iy < ch and int(cur[iy * cw + ix]) >= 0: known += 1
    return {"known_reference_cells": known, "reference_free_cells": denominator,
            "coverage_percent": 100.0 * known / denominator if denominator else None,
            "status": "PASS" if denominator else "COVERAGE_REFERENCE_NOT_VERIFIED"}

def cumulative_distance(poses: list[dict]) -> float:
    return sum(math.hypot(float(b["x"])-float(a["x"]), float(b["y"])-float(a["y"])) for a, b in zip(poses, poses[1:]))

def target_metrics(samples: list[dict], target: float) -> dict:
    reached = next((s for s in samples if float(s["coverage_percent"]) >= target), None)
    return {"target_coverage_reached": reached is not None,
            "time_to_target_coverage": None if reached is None else reached["sim_time_s"],
            "distance_to_target_coverage": None if reached is None else reached["distance_m"],
            "final_coverage": samples[-1]["coverage_percent"] if samples else None}

def write_samples(path: Path, samples: list[dict]) -> None:
    fields = ["sim_time_s", "wall_time_s", "coverage_percent", "distance_m"]
    with path.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=fields); writer.writeheader(); writer.writerows({k: row[k] for k in fields} for row in samples)
