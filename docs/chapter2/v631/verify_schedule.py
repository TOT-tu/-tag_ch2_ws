"""Separate CLI processes for each advance and block review. No real execution."""
import csv
import hashlib
import json
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[3]
state = Path(sys.argv[1]).resolve()
template = ROOT/"docs/chapter2/第二章60局实验槽位_未冻结.csv"
with template.open() as stream:
    planned = list(csv.DictReader(stream))


def require(ok):
    if not ok:
        raise ValueError("offline schedule mismatch")


def run(operation,*args):
    text = subprocess.check_output(
        [sys.executable,"-m","scripts.e2.run_60_slot_batch","--state",str(state),
         "--rehearse",operation,*args],cwd=ROOT,text=True)
    record = json.loads(text)
    require(record["formal_runs"] == 0 and record["scope"] == "OFFLINE_REHEARSAL_ONLY")
    print(text.strip(),flush=True)
    return record


require(run("init")["next_slot"]==1)
keys=set()
ids=set()
for end in range(5,61,5):
    if end==10:
        require(run("advance","--limit","2")["sealed"]==7)
        require(run("advance","--fault","algorithm")["next_slot"]==9)
        require(run("status")["sealed"]==8)
    result = run("advance")
    require(result["state"]=="REVIEW" and result["sealed"]==end)
    for n in range(end-4,end+1):
        folder=state/f"slot-{n:02d}"
        seal=json.loads((folder/"seal.json").read_text())
        for path,digest in seal["files"].items():
            require(hashlib.sha256((folder/path).read_bytes()).hexdigest()==digest)
        row=planned[n-1]
        identity=json.loads((folder/"ev.identity_manifest.json").read_text())
        require(identity["start_alias"]==row["alias"] and identity["algorithm_id"]==row["algorithm_id"])
        require(identity["repetition"]==int(row["repetition"]))
        require(seal["result"]["outcome"]==("ALGORITHM_FAILURE" if n==8 else "SUCCESS"))
        ids.add(identity["run_id"])
        keys.add(identity["plan_key"])
    require(len(keys)==len(ids)==end)
    last=run("review","--through",str(end))
require(last["state"]=="FINISHED" and last["simulated_starts"]==60)
require(last["outcomes"]==dict(SUCCESS=59,ALGORITHM_FAILURE=1))
require(run("advance")==last)
