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
