"""Extract archived pooled points and verified Nav2 raw bytes. No ROS."""
import gzip
import hashlib
import json
from pathlib import Path
import struct
import sys

episode, out = map(Path, sys.argv[1:])
out.mkdir()
meta = episode / "metrics/full_map_artifacts/terminal_failure_last_valid.json"
grid = json.loads(meta.read_bytes())
occ = gzip.decompress(meta.with_suffix(".int8.gz").read_bytes())
if (not grid["run_id"].endswith("_87003") or grid["origin_orientation_xyzw"] != [0, 0, 0, 1]
        or hashlib.sha256(occ).hexdigest() != grid["data_sha256"]):
    raise ValueError("occupancy identity")
(out/"occupancy").write_bytes(occ)
versions = {}
for path in sorted((episode/"raw_costmap_pairs").glob("*.json")):
    event = json.loads(path.read_bytes())
    data = (path.parent/Path(event["pair_evidence_path"]).name).read_bytes()
    for role in ("frozen", "current"):
        w, h, _, _, version, _, res, x, y, yaw, n = struct.unpack_from("<QQqqQQddddQ", data, 19)
        payload, data = data[:107+n], data[107+n:]
        if (not payload.startswith(b"TAG_CH2_RAW_COST_V1") or len(payload)!=107+w*h
                or hashlib.sha256(payload).hexdigest()!=event[role+"_cost_sha256"]):
            raise ValueError(path)
        if 35 <= version <= 40:
            if ([w,h,res,x,y,yaw] != [grid["width"],grid["height"],grid["resolution_m"],
                                      *grid["origin_position_xyz"][:2],0] or n!=len(occ)
                    or versions.setdefault(version,payload[107:])!=payload[107:]):
                raise ValueError("geometry or content mismatch")
    if data:
        raise ValueError("trailing bytes")
with (out/"cases").open("x") as cases:
    for i in range(5,11):
        record = json.loads((episode/f"decision_{i}.json").read_bytes())
        pool = record["candidate_pool_pre_truncation"]
        points = sorted((c for c in pool["valid_candidates"] if c["admitted_to_pool"]),
                        key=lambda c:c["pooled_candidate_id"])
        if (record["decision_id"]!=i or pool["cost_content_version"]!=30+i
                or [c["pooled_candidate_id"] for c in points]!=[1,2,3,4]):
            raise ValueError(i)
        (out/str(i)).write_bytes(versions[i+30])
        print(i,grid["width"],grid["height"],grid["resolution_m"],*grid["origin_position_xyz"][:2],file=cases)
        for point in [pool["robot_position"]]+[c["representative_position"] for c in points]:
            print(point["x"],point["y"],file=cases)
