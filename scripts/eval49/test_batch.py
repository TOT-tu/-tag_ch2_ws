from batch import pending
import json
import unittest
import tempfile
from pathlib import Path
from contracts import plan,validate_request,completed
from audit import trajectory,terminals


class Tests(unittest.TestCase):
    def test_plan(self):
        self.assertEqual(len(plan(False)),96)
        self.assertEqual(len(plan(False,'bookstore')),48)
        self.assertEqual(len(plan(False,block='C0-N1')),4)
        self.assertEqual(len(plan()),8)
        for r in plan():
            validate_request(r)
            with self.assertRaisesRegex(ValueError,'NOT_AUTHORIZED'):
                validate_request(dict(r,seed=1))
        with self.assertRaisesRegex(ValueError,'NOT_AUTHORIZED'):
            validate_request(plan(False)[0])

    def test_partial(self):
        with tempfile.TemporaryDirectory() as d:
            r = plan()[0]
            self.assertFalse(completed(Path(d),r))
            p = Path(d)/str(r['run_id'])
            p.mkdir()
            with self.assertRaisesRegex(ValueError,'UNRESOLVED_SLOT'):
                completed(Path(d),r)
            with self.assertRaisesRegex(ValueError,'UNRESOLVED_SLOT'):
                pending(Path(d),plan(scene='corridor'))
            (p/'accepted.json').write_text(json.dumps(dict(request=r,starts=2,clean=True)))
            with self.assertRaisesRegex(ValueError,'INVALID_RECEIPT'):
                completed(Path(d),r)

    def test_observer(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d)/'nav_diagnostic'
            p.mkdir()
            f = p/'navigate_status.jsonl'
            def write(status):
                f.write_text('\n'.join(json.dumps(dict(episode_id='e',goal_uuid=str(i),event_type=s))
                             for i,s in enumerate(['ABORTED',status])))
            write('EXECUTING')
            with self.assertRaisesRegex(ValueError,'UNKNOWN_TERMINAL'):
                terminals(Path(d),'e')
            write('SUCCEEDED')
            self.assertEqual(terminals(Path(d),'e'),{'0':6,'1':4})
            with self.assertRaisesRegex(ValueError,'FOREIGN_ACTION'):
                terminals(Path(d),'other')

    def test_recorded(self):
        p = Path.home()/'TAG_CH2_V645/runs/645001/episode'
        ep = 'CH2_V645_PILOT_FULL_PLANCOST_DA_DIRECTION_V1_S1_645001'
        self.assertEqual(len(terminals(p,ep)),11)
        self.assertGreaterEqual(trajectory(p,ep)[0],0)
        json.dumps(trajectory(p,ep))

    def test_reject_legacy_blacklist_boundary(self):
        from batch import RUNS
        from audit import audit,read
        e = RUNS/'649004/episode'
        with self.assertRaisesRegex(ValueError,'METRIC_END'):
            audit(e,read(e/'request.json'))

    def test_blocked_is_not_empty(self):
        import shutil
        from batch import RUNS
        from audit import audit,read
        with tempfile.TemporaryDirectory() as d:
            e = Path(d)/'episode'
            shutil.copytree(RUNS/'649004/episode',e)
            r = dict(read(e/'request.json'),method='WFD',implementation='benchmark_nearest')
            (e/'request.json').write_text(json.dumps(r))
            (e/'result.json').write_text(json.dumps(dict(read(e/'result.json'),reason='EMPTY_VALID')))
            path = e/'timeline.jsonl'
            trace = [json.loads(line) for line in path.read_text().splitlines()]
            pos = next(i for i,x in enumerate(trace) if x['kind']=='END')
            trace[pos]['reason'] = 'EMPTY_VALID'
            trace.insert(pos,dict(kind='WFD_SELECTION',state='BLOCKED_WAIT',centroids=1,xy=[1,2]))
            path.write_text('\n'.join(map(json.dumps,trace)))
            with self.assertRaisesRegex(ValueError,'WFD_NOT_EMPTY'):
                audit(e,r)

    def test_recovery(self):
        from batch import RUNS,verify_not_started
        import shutil
        with tempfile.TemporaryDirectory() as d:
            parent = Path(d)/'649003'
            shutil.copytree(RUNS/'649003',parent)
            verify_not_started(parent)
            self.assertEqual(pending(Path(d),plan())[2]['run_id'],649013)
            with (parent/'episode/timeline.jsonl').open('a') as f:
                print('{"kind":"START_ATTEMPT"}',file=f)
            with self.assertRaisesRegex(ValueError,'START_UNCERTAIN'):
                pending(Path(d),plan())

    def test_new_admission(self):
        from batch import RUNS,wfd_probe,wfd_trial
        self.assertEqual(wfd_probe()['status'],'NO_START')
        self.assertEqual(wfd_trial()['seed'],plan()[2]['seed'])
        self.assertNotEqual(wfd_trial()['run_id'],wfd_probe()['run_id'])
        import shutil
        with tempfile.TemporaryDirectory() as d:
            for n in ('649003','649013'):
                shutil.copytree(RUNS/n,Path(d)/n)
            with self.assertRaisesRegex(ValueError,'WFD_PROBE_REQUIRED'):
                pending(Path(d),plan())

    def test_continuation(self):
        from batch import continuation
        with tempfile.TemporaryDirectory() as d:
            trials = continuation(Path(d))
            self.assertEqual([r['run_id'] for r in trials],[649004,649033,649005,649006,649007,649008])
            self.assertEqual([r['implementation'] for r in trials if r['method']=='WFD'],['benchmark_nearest']*2)
            for r in trials:
                validate_request(r)
            (Path(d)/'649004').mkdir()
            with self.assertRaisesRegex(ValueError,'UNRESOLVED_SLOT'):
                continuation(Path(d))
            (Path(d)/'649004/blacklist.json').write_text('{}')
            with self.assertRaisesRegex(ValueError,'NOT_EXHAUSTED'):
                continuation(Path(d))

    def test_c0_prerequisite(self):
        from corridor import prior, RUNS
        import shutil
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            for n in ('649004','649033'):
                shutil.copytree(RUNS/n,root/n)
            self.assertEqual([r['method'] for r in prior(root)],['JDA','ME','O12','WFD'])
            (root/'649005').mkdir()
            with self.assertRaisesRegex(ValueError,'COHORT'):
                prior(root)
            (root/'649033/container.log').write_text('ValueError: STALE_MAP')
            with self.assertRaisesRegex(ValueError,'TIMEOUT'):
                prior(root)
