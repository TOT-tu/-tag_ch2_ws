import json
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path
from scripts.e2.v635_batch import WORK, TOOLS


class Shutdown(unittest.TestCase):
    def test_replay_and_faults(self):
        name='B0-R1_J_635004'
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            p=Path('runs')/name
            shutil.copytree(WORK/p,root/p)
            shutil.copy2(WORK/(name+'.flush.json'),root)
            e=root/p/'episode'
            def run():
                return subprocess.run(['python3','-B',TOOLS/'bridge.py',p],cwd=root,capture_output=True,text=True)
            self.assertIn('WARN_SLAM_SHUTDOWN_RAW_FAIL_MINUS6',run().stdout)
            log=e/'benchmark.log'
            raw=log.read_text()
            for text,reason in [
                (raw.replace('1797784130.306588685','1797784100.306588685'),'signal timestamp'),
                (raw.replace('exit code -6','exit code -11'),'unapproved death'),
                ('[ERROR] runtime failure\n'+raw,'runtime fault'),
                (raw.replace('context cannot be slept','other failure'),'shutdown signature/order')]:
                log.write_text(text)
                fail=run()
                self.assertNotEqual(fail.returncode,0)
                self.assertIn(reason,fail.stderr)
            log.write_text(raw)
            trace=e/'process_cleanup_trace.jsonl'
            lines=trace.read_text()
            trace.write_text(lines+json.dumps({'event':'FAILED','identity_file':'benchmark_process_identity.json'})+'\n')
            self.assertIn('MEMBERS_REMAIN',run().stderr)
            trace.write_text(lines)
            f=e/'metrics/full_map_artifacts/exploration_end.json'
            f.touch()
            self.assertIn('st_mtime_ns',run().stderr)
            f.unlink()
            self.assertIn('FileNotFoundError',run().stderr)
