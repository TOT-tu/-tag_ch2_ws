"""No Gazebo, no robot. Inject a failing upstream deadline into the episode entry."""
import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
import episode
import runtime
from contracts import plan
from adapters import Session


class EntryTests(unittest.TestCase):
    def test_refresh_before_attempt(self):
        from adapters import External
        from geometry_msgs.msg import TransformStamped
        from types import SimpleNamespace
        import time
        s = External.__new__(External)
        s.received = time.monotonic()
        t = TransformStamped()
        t.transform.translation.x = 1.25
        clock = SimpleNamespace(nanoseconds=5_000_000_000)
        s.node = SimpleNamespace(get_clock=lambda:SimpleNamespace(now=lambda:clock))
        samples = iter([1,1,5_000_000_000,5_100_000_000])
        s.transform = lambda:(t,next(samples))
        def poll(ready,limit):
            self.assertFalse(ready())
            clock.nanoseconds += 100_000_000
            self.assertFalse(ready())
            self.assertFalse(hasattr(s,'origin'))
            self.assertTrue(ready())
        s.wait = poll
        with patch('adapters.trace') as evidence:
            s.before_start()
            self.assertEqual(s.origin.position.x,1.25)
            evidence.assert_called_once()
            for delta in (10**9,-10**9):
                with self.assertRaisesRegex(ValueError,'STALE_TF'):
                    s.checked_pose(t,clock.nanoseconds+delta,clock.nanoseconds)

    def test_own_parameter_service(self):
        import rclpy
        rclpy.init()
        instance = Session(None,plan()[2])
        try:
            for value,outcome in ((True,'PASS'),(False,'FAIL')):
                instance.expected = {'/evaluation':{'use_sim_time':value}}
                status,data = instance.read_parameters()
                self.assertEqual(status,outcome)
                self.assertIs(data['parameter_results']['/evaluation'][0]['actual_value'],True)
        finally:
            instance.node.destroy_node()
            rclpy.shutdown()

    def test_prestart_cleanup(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root/'request.json').write_text(json.dumps(plan()[0]))
            def expired(stack,r,cfg):
                stack.launch('fixture','sleep','120')
                raise TimeoutError('synthetic_get_state')
            with patch.object(episode,'E',root),patch.object(runtime,'E',root),\
                 patch.object(episode,'benchmark',expired),patch.object(episode,'collectors') as collectors:
                with self.assertRaisesRegex(TimeoutError,'synthetic_get_state'):
                    episode.main()
                collectors.assert_not_called()
                self.assertNotIn('START_ATTEMPT',(root/'timeline.jsonl').read_text())
                self.assertEqual(json.loads((root/'cleanup.json').read_text())['failed'],[])

    def test_idle(self):
        s = Session.__new__(Session)
        s.goals = {'a':4,'b':2}
        self.assertFalse(s.idle())
        s.goals['b'] = 5
        self.assertTrue(s.idle())

    def test_launch(self):
        import runpy
        with patch('pathlib.Path.read_text',autospec=True,side_effect=self.fixture_reader()):
            launch = runpy.run_path('benchmark.launch.py')['generate_launch_description']()
        self.assertGreater(len(launch.entities),10)

    def fixture_reader(self):
        original = Path.read_text
        def get(path,*args,**kwargs):
            if str(path)=='/episode/request.json':
                return json.dumps(plan()[0])
            return original(path,*args,**kwargs)
        return get
