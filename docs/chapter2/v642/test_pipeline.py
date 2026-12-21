"""Local, offline replay of the V642 execution and stop policy, no ROS."""
import tempfile,shutil,unittest
from unittest.mock import patch
from batch import *
from scripts.e1.prestart_parameter_gate import expected_parameters
from scripts.e2.formal_seed import seed_identity
from scripts.e2.v635.outcome import loss
import re
class Pipeline(unittest.TestCase):
    def test_prestart(self):
        src=Path.home()/'TAG_CH2_V641/runs'
        with tempfile.TemporaryDirectory() as temp:
            t=Path(temp)
            p=t/'641002'
            for item in src.glob('641002*'):
                if item.is_dir():shutil.copytree(item,p)
                else:shutil.copyfile(item,t/item.name)
            self.assertTrue(cold(t,641002))
            e=p/'episode'
            s=e/'process_cleanup_summary.txt'
            content=s.read_text()
            for alt in ('SEND_ATTEMPTED','SENT_CONFIRMED'):
                s.write_text(content.replace('NOT_SENT',alt))
                self.assertFalse(cold(t,641002))
            s.write_text(content)
            p.with_suffix('.cleanup.txt').write_text('absent_verified=false')
            self.assertFalse(cold(t,641002))
    def test_unknown_run(self):
        with self.assertRaisesRegex(ValueError,'V642_ID'):
            reference(635013,'bookstore','B1',1,20263403)
    def test_config(self):
        base=Path('runner/scripts/e2')
        cfg=base/'e2_pilot_configuration.json'
        def check(y):
            return expected_parameters('ORIGINAL_MRTSP',y,cfg,'revision','episode','/tmp')
        y=base/'config/original_mrtsp_explorer.yaml'
        spec=check(y)
        self.assertEqual(list(spec),['/frontier_explorer'])
        self.assertEqual(len(spec['/frontier_explorer']),44)
        with tempfile.TemporaryDirectory() as tmp:
            f=Path(tmp)/'bad.yaml'
            for field in ('dp_solver_candidate_limit','dp_planning_horizon'):
                f.write_text(y.read_text().replace(field+': 4',field+': 8'))
                with self.assertRaisesRegex(ValueError,'EXPLORER_YAML_MODE_CONTRACT_MISMATCH.*'+field):check(f)
        with patch.dict(os.environ,TAG_CH2_V642_ID='642002',TAG_CH2_V641_REFERENCE='13'):
            with self.assertRaisesRegex(ValueError,'V642_RUN'):seed_identity(13)
    def test_research(self):
        e=next((Path.home()/'TAG_CH2_V635/runs').glob('*635062/episode'))
        log=(e/'frontier_explorer.log').read_text()
        terms=re.findall(r'dispatch_id=(\d+) NavigateToPose terminal_status=(\d+) goal_uuid=(\w+)',log)
        events=[json.loads(l) for l in (e/'metrics/episode_boundary_events.jsonl').read_text().splitlines()]
        self.assertEqual(loss(e,events,terms,log,events[0]['episode_id']),'TIME_LIMIT_REACHED')
    def test_freeze_and_space(self):
        with patch('batch.shutil.disk_usage') as disk,patch('batch.sp.call') as run:
            disk.return_value.free=1024
            with self.assertRaisesRegex(RuntimeError,'DISK'):one(642001)
            run.assert_not_called()
        with patch('batch.sp.check_output',return_value=b''),patch('batch.sp.run',side_effect=sp.CalledProcessError(1,'sha256sum')),patch('batch.one') as run:
            with self.assertRaises(sp.CalledProcessError):batch([642001])
            run.assert_not_called()
    def test_serial(self):
        with patch('batch.sp.check_output',return_value=b''),patch('batch.sp.run') as verify,patch('batch.one',side_effect=[(False,True,False)]*2) as run:
            with self.assertRaisesRegex(RuntimeError,'STOP'):batch([642001,642002,642003],1)
            self.assertEqual(run.call_count,2)
            self.assertEqual(verify.call_count,1)
    def test_scheduler(self):
        with patch('batch.sp.check_output',return_value=b''),patch('batch.sp.run'),patch('batch.one',side_effect=[(False,True,True),(True,True,False)]) as call:
            batch([642001])
            self.assertEqual([c.args[0] for c in call.call_args_list],[642001,642011])
        for faults in [[(False,True,True)]*2,[(False,False,False)]]:
            with patch('batch.sp.check_output',return_value=b''),patch('batch.sp.run'),patch('batch.one',side_effect=faults) as call:
                with self.assertRaisesRegex(RuntimeError,'STOP'):batch([642001])
                self.assertEqual(len(faults),call.call_count)
if __name__=='__main__':unittest.main()
