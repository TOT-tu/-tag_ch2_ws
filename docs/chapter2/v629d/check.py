"""Verify the complete timing sample and classify archived 87013 decisions."""
import csv
import hashlib
import json
from pathlib import Path
import statistics
import sys

csv_file, episode = map(Path, sys.argv[1:])
with csv_file.open() as stream:
    rows = list(csv.DictReader(stream))
if [(int(r["decision"]),int(r["repeat"])) for r in rows] != [
        (d,i) for d in range(5,11) for i in range(100)]:
    raise ValueError("incomplete sample")
if not all(int(r["ns"]) > 0 and [int(r[k]) for k in
           ("valid","truncated","empty","no_valid_cost")] == [16,0,0,0] for r in rows):
    raise ValueError("unexpected risk status")
ms = sorted(int(r["ns"])/1e6 for r in rows)
print("n median_ms nearest_rank_p95_ms max_ms", len(ms),statistics.median(ms),ms[569],ms[-1])
files = sorted(episode.glob("decision_[0-9]*.json"))
records = [f for f in files if not f.name.endswith("_traces.json")]
if len(records) != 14:
    raise ValueError("unexpected decision count")
for i in range(1,15):
    raw = (episode/f"decision_{i}.json").read_bytes()
    d = json.loads(raw)
    rebuild = i in (2,4,5)
    reason = ("HARD_INVALIDATION:QUERY_SELECTION:MAP_REBUILD_REQUIRED:GEOMETRY_REBUILD_REQUIRED:"
              if rebuild else "COMPLETED:COMPLETED:DECISION_SELECTED:")
    if (d["decision_id"] != i or d["selection_strategy"] != "FULL_PLANCOST_DA_DIRECTION_V1"
            or d["status"] != (4 if rebuild else 1) or not d["reason"].startswith(reason)
            or d["candidate_pool_pre_truncation"]["joint_snapshot_id"] <= 0):
        raise ValueError(i)
    print(i,hashlib.sha256(raw).hexdigest(),d["reason"])
