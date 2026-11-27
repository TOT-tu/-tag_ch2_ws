#!/usr/bin/env python3
"""CR4 offline production-path gates; no ROS or Action calls."""
from __future__ import annotations
import json, sys, tempfile, time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path[:0]=[str(ROOT/"c3"), str(ROOT/"c4"), str(Path(__file__).parents[2]/"c3"/"tests")]
from c3_batch_coordinator import C3BatchCoordinator
from test_c3_batch_coordinator import FakeRunner
from reference_authorization_ledger import acquire

class SlowRunner(FakeRunner):
    def run(self, request_path, audit_path, context_dir):
        time.sleep(0.01)
        return super().run(request_path, audit_path, context_dir)

def main() -> int:
    import argparse
    ap=argparse.ArgumentParser(); ap.add_argument("--problem",type=Path,required=True); ap.add_argument("--context",type=Path,required=True)
    a=ap.parse_args()
    with tempfile.TemporaryDirectory(prefix="tag_ch2_cr4_gates_") as td:
        root=Path(td); ledger=root/"ledger.json"
        record={"task_id":"CR4-TEST","problem_id":"p","problem_manifest_sha256":"a"*64,"max_action_submissions":36}
        acquire(ledger,record)
        try: acquire(ledger,record); raise AssertionError("cross-output authorization was accepted")
        except RuntimeError as e: assert str(e)=="AUTHORIZATION_ALREADY_CONSUMED"
        coordinator=C3BatchCoordinator.create_new(a.problem,a.context,root/"batches",SlowRunner(),"123e4567-e89b-42d3-a456-426614177001")
        result=coordinator.run(max_relations=None) if False else None
        coordinator.deadline_s=0.001
        result=coordinator.run(max_relations=None)
        assert result["deadline_exhausted"] is True and result["completed"] is False
        assert coordinator.runner_invocation_count <= 1
    print(json.dumps({"status":"PASS","cross_batch_authorization":"PASS","deadline_gate":"PASS","action_submitted":False,"evidence_type":"SYNTHETIC_TEST"},sort_keys=True))
    return 0
if __name__=="__main__": raise SystemExit(main())
