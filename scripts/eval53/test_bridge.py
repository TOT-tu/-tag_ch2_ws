import json
import unittest
from unittest.mock import patch
import run
from shutdown import exits
from contracts import read

class Bridge(unittest.TestCase):
    e=run.batch.RUNS/'653010/episode'

    def test_recorded(self):
        result=run.batch.evaluate(self.e.parent,read(self.e/'request.json'))
        self.assertEqual((result['endpoint'],result['actions'],result['first_return']),('PASS',14,True))
        self.assertIn(dict(node='parameter_bridge',pid=71,code=-6),result['warning'])
        with self.assertRaisesRegex(ValueError,'PROBE_CHILD_EXIT'):
            exits(self.e,probe=True)

    def test_invalid(self):
        path=self.e/'timeline.jsonl'
        for kind,key,value,error in [
            ('BRIDGE_SIGINT','target',72,'RUNTIME_DEATH'),
            ('PINNED','members',[],'RUNTIME_DEATH'),
            ('BRIDGE_SIGINT','start_ticks',1,'RUNTIME_DEATH'),
            ('BRIDGE_EXITED','target',72,'RUNTIME_DEATH'),
            ('BRIDGE_SIGINT','wall_ns',1,'LATE_FILE'),
            ('REAP','empty',False,'RESIDUAL')]:
            events=[json.loads(l) for l in path.read_text().splitlines()]
            next(x for x in events if x['kind']==kind and x.get('role')=='benchmark')[key]=value
            original=type(path).read_text
            def replay(p,*a,**kw):
                return '\n'.join(map(json.dumps,events)) if p==path else original(p,*a,**kw)
            with self.subTest(kind=kind,key=key),patch.object(type(path),'read_text',replay):
                with self.assertRaisesRegex(ValueError,error):
                    exits(self.e)

if __name__=='__main__':
    unittest.main()
