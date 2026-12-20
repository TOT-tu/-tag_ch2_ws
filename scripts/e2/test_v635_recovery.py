import unittest
import subprocess
from scripts.e2.v635_batch import WORK,TOOLS,rows
from pathlib import Path
import json


class Recovery(unittest.TestCase):
    def test_production(self):
        for slot,r in enumerate(rows(1,5),1):
            out=subprocess.check_output(['python3','-B',TOOLS/'formal.py',str(slot)],cwd=WORK,text=True)
            self.assertEqual(json.loads(out.splitlines()[-1])['nav_aborted_count'],int(slot==5))

    def test_faults(self):
        r=rows(5,5)[0]
        e=Path(r['evidence_path'])/'episode'
        log=(e/'frontier_explorer.log').read_text()
        line,=[x for x in log.splitlines() if 'NavigateToPose terminal_status=6' in x]
        code=(TOOLS/'formal.py').read_text().split("log=(e/'frontier_explorer.log').read_text()")[1]
        for bad in [log.replace(line,''),log+line,log.replace('terminal_status=6','terminal_status=9'),
                    log.replace('terminal_status=4','terminal_status=6'),
                    log.replace('terminal_status=6 goal_uuid=', 'terminal_status=6 goal_uuid=f')]:
            with self.assertRaises(AssertionError):
                exec(code,dict(log=bad,r=r,e=e,json=json,re=__import__('re')))
