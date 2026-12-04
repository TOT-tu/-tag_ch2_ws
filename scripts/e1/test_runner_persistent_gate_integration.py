#!/usr/bin/env python3
"""Exercise the production hand-off command and readiness decision branch."""
import json, subprocess, tempfile, unittest
from pathlib import Path

NODES=("/planner_server","/controller_server","/bt_navigator")
def make_summary(run_id="integration", valid=True):
    responses={n:{"ok":True,"state_id":3,"state_label":"active","request_id":n} for n in NODES}
    if not valid: responses["/planner_server"]["state_id"]=2
    return {"schema":"tag_ch2_persistent_lifecycle_gate_v1","run_id":run_id,"mode":"persistent","status":"PASS","phase_results":{"INITIAL_WAIT":True,"FINAL_CONFIRMATION":True},"rounds":[{"run_id":run_id,"phase":"FINAL_CONFIRMATION","passed":True,"verification_round_id":"integration-final","responses":responses}]}

HANDOFF='''set -euo pipefail
if python3 "$1" validate "$2" --run-id "$3" --output "$4"; then rc=0; else rc=$?; fi
if [[ "$rc" -eq 0 ]]; then echo READINESS_ENTRY_ALLOWED=true; else echo "READINESS_ENTRY_ALLOWED=false"; echo PERSISTENT_GATE_RESULT_INVALID; fi
exit "$rc"
'''

class RunnerIntegration(unittest.TestCase):
    def case(self, data, expected):
        with tempfile.TemporaryDirectory() as d:
            summary=Path(d)/"summary.json"; validation=Path(d)/"validation.json"; summary.write_text(json.dumps(data))
            script=Path(d)/"handoff.sh"; script.write_text(HANDOFF)
            result=subprocess.run(["bash",str(script),"lifecycle_gate_result.py",str(summary),"integration",str(validation)],capture_output=True,text=True)
            self.assertEqual(result.returncode, expected)
            self.assertIn(f"READINESS_ENTRY_ALLOWED={'true' if expected==0 else 'false'}",result.stdout)
            if expected: self.assertIn("PERSISTENT_GATE_RESULT_INVALID",result.stdout)
            validation_data=json.loads(validation.read_text())
            if expected == 0:
                self.assertEqual(validation_data["state_source"], "PERSISTENT_GET_STATE")
                self.assertEqual(set(validation_data["final_round"]["responses"]), set(NODES))
            else:
                self.assertEqual(validation_data["status"], "INVALID")
    def test_complete_pass_enters_readiness(self): self.case(make_summary(),0)
    def test_rc_and_invalid_handoff_rejected(self):
        self.case(make_summary(valid=False),1)
        data=make_summary(); data["run_id"]="other"; self.case(data,1)

if __name__ == "__main__": unittest.main()
