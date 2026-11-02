#!/usr/bin/env python3
"""Summarize preserved probe evidence without changing or reconstructing maps."""
import json
from pathlib import Path
import statistics
import sys


def seconds(stamp):
    return stamp["sec"] + 1e-9 * stamp["nanosec"]


def main():
    source = Path(sys.argv[1])
    data = json.loads(source.read_text())
    result = {key: data[key] for key in ("source", "duration_wall_s", "domain_id", "tf", "odom", "clock")}
    result["source_file"] = str(source)
    result["topics"] = {}
    for name, record in data["topics"].items():
        compact = {key: value for key, value in record.items() if key != "samples"}
        samples = record.get("samples", [])
        if samples:
            compact["first"] = samples[0]
            compact["last"] = samples[-1]
            compact["unique_content_hashes"] = len({s.get("sha256") for s in samples})
            if "width" in samples[0]:
                geometry_fields = ("width", "height", "resolution", "origin_position", "origin_orientation")
                compact["geometry_unchanged"] = all(
                    all(sample.get(key) == samples[0].get(key) for key in geometry_fields)
                    for sample in samples)
                compact["all_lengths_match"] = all(s["length_matches"] for s in samples)
                compact["all_encodings_valid"] = all(s.get("invalid", 0) == 0 for s in samples)
            # Ignore the retained-first interval when estimating steady publication rate.
            intervals = [b["received_monotonic"] - a["received_monotonic"]
                         for a, b in zip(samples[1:], samples[2:])]
            if intervals:
                compact["wall_period_median_excluding_retained_first"] = statistics.median(intervals)
                compact["wall_hz_median_excluding_retained_first"] = 1 / statistics.median(intervals)
            header_intervals = [seconds(b["stamp"]) - seconds(a["stamp"])
                                for a, b in zip(samples[1:], samples[2:])
                                if "stamp" in a and "stamp" in b]
            if header_intervals:
                compact["header_period_median_excluding_retained_first"] = statistics.median(header_intervals)
        result["topics"][name] = compact
    occ = data["topics"]["/map"]["samples"][-1]
    cost = data["topics"]["/global_costmap/costmap_raw"]["samples"][-1]
    result["latest_pair"] = {
        "same_frame": occ["frame_id"] == cost["frame_id"],
        "same_geometry": all(occ[key] == cost[key] for key in (
            "width", "height", "resolution", "origin_position", "origin_orientation")),
        "occupancy_corners_world": occ["corners_world"],
        "cost_corners_world": cost["corners_world"],
        "stamp_absolute_difference_s": abs(seconds(occ["stamp"]) - seconds(cost["stamp"])),
        "clock_age_map_s": data["clock"]["last"]["simulation_seconds"] - seconds(occ["stamp"]),
        "clock_age_raw_cost_s": data["clock"]["last"]["simulation_seconds"] - seconds(cost["stamp"]),
    }
    print(json.dumps(result, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
