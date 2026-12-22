"""Real archived sensor/goal data, synthetic formal requests, no ROS launch."""
import contextlib
import io
import json
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
import batch
from contracts import read,plan,retry
from audit import rows,terminals
from outcome import endpoint

ARCH = Path.home()/'TAG_CH2_V649/runs'


def put(p,x):
    p.write_text(json.dumps(x))


def fixture(root,r,n):
    folder = root/str(r['run_id'])
    shutil.copytree(ARCH/str(n),folder,ignore=shutil.ignore_patterns('*.sock'))
    e = folder/'episode'
    old = read(e/'request.json')['episode_id']
    def bind(v):
        if isinstance(v,dict):
            return {k:bind(x) for k,x in v.items()}
        if isinstance(v,list):
            return [bind(x) for x in v]
        return r['episode_id'] if v==old else v
    for p in e.rglob('*.json'):
        put(p,bind(read(p)))
    for p in e.rglob('*.jsonl'):
        p.write_text(''.join(json.dumps(bind(x))+'\n' for x in rows(p)))

    import hashlib
    (e/"request.json").write_text(json.dumps(r,indent=2))
    (e/"episode_request.json").write_bytes((e/"request.json").read_bytes())
    env = rows(e/"timeline.jsonl")[0]
    for f in (e/"metrics/full_map_artifacts").glob("*.json"):
        m=read(f)
        if "source_identity" in m:
            m["source_identity"]=dict(algorithm_runtime_sha=env["algorithm"],explorer_runtime_sha=env["explorer"],episode_request_sha256=hashlib.sha256((e/"request.json").read_bytes()).hexdigest())
            put(f,m)
    seed=read(e/"gazebo_seed.json")
    seed["cmd"][1]=seed["cmd"][1].rsplit(" ",1)[0]+" "+str(r["seed"])
    put(e/"gazebo_seed.json",seed)
    t = rows(e/'timeline.jsonl')
    if n==649003:
        t.append(dict(kind='EXCEPTION',error='TimeoutError',message='PARAMETER_READ_TIMEOUT:/evaluation'))
    if n==649033:
        pos = next(i for i,x in enumerate(t) if x['kind']=='STOP_CONFIRMED')
        t.insert(pos,dict(kind='END',reason='WALL_TIMEOUT',monotonic_ns=t[pos]['monotonic_ns']))
        put(e/'result.json',dict(reason='WALL_TIMEOUT',episode_id=r['episode_id']))
        put(e/'actions.json',terminals(e,r['episode_id']))
    if n==649004:
        events = rows(e/'metrics/episode_boundary_events.jsonl')
        events[1]['event']='ALL_BLACKLISTED'
        (e/'metrics/episode_boundary_events.jsonl').write_text(''.join(json.dumps(x)+'\n' for x in events))
        p = e/'metrics/episode_interval_metrics.json'
        put(p,dict(read(p),exploration_end_event='ALL_BLACKLISTED'))
    for x in t:
        if x['kind']=='BRIDGE_SIGINT':
            x['wall_ns']=max(p.stat().st_mtime_ns for p in e.rglob('*'))+10**9
    (e/'timeline.jsonl').write_text(''.join(json.dumps(x)+'\n' for x in t))
    return e


class Formal(unittest.TestCase):
    def test_controlled_cold_reconcile(self):
        from outcome import cold, cleanup
        r=self.me
        folder=self.root/str(r['run_id'])
        shutil.copytree(batch.RUNS/folder.name,folder,ignore=shutil.ignore_patterns('receipt.json'))
        e=folder/'episode'
        with self.assertRaisesRegex(ValueError,'CLEANUP'):
            cleanup(folder,r)
        path=e/'timeline.jsonl'
        original=rows(path)
        for kind,fields in [('REAP',dict(empty=False)),('REAP',dict(code=-9)),
                            ('AFTER',dict(result='FAILED')),('BEFORE',dict(action='UNKNOWN'))]:
            changed=[dict(x,**fields) if x['kind']==kind and (kind=='REAP' or
                     x.get('action')=='SIGTERM') else x for x in original]
            path.write_text(''.join(json.dumps(x)+'\n' for x in changed))
            with self.assertRaisesRegex(ValueError,'CLEANUP'):
                cold(folder,r)
        path.write_text(''.join(json.dumps(x)+'\n' for x in original))
        for name,label in [('actions.json','START_UNCERTAIN'),('control.json','ACTION_UNCERTAIN')]:
            put(e/name,{})
            with self.assertRaisesRegex(ValueError,label):
                cold(folder,r)
            (e/name).unlink()
        entry=read(folder/'reservation.json')
        entry['output']=str(folder)
        put(folder/'reservation.json',entry)
        reg=self.root.parent/'registry.json'
        put(reg,dict(reservations=[entry]))
        batch.status(self.root.parent,state='HOLD',request=r,error="ValueError('CLEANUP')")
        with patch.multiple(batch,BASE=self.root.parent,RUNS=self.root,DEFAULT_REGISTRY=reg), \
             patch('sys.argv',['batch.py','reconcile','--block',r['block'],'--authorized']), \
             contextlib.redirect_stdout(io.StringIO()):
            batch.main()
            with self.assertRaises(ValueError):
                batch.main()
        receipt=read(folder/'receipt.json')
        self.assertEqual((receipt['state'],receipt['starts'],receipt['killed_children']),('COLD',0,[270]))
        self.assertEqual(batch.inspect(self.root,[r]),([],[retry(r)]))

    def test_original_map_identity_replay(self):
        from outcome import evaluate
        source=Path.home()/'TAG_CH2_V650/runs/650001'
        r=read(source/'episode/request.json')
        result=evaluate(source,r)
        self.assertEqual((result['endpoint'],result['reason'],result['first_return']),
                         ('PASS','EMPTY_VALID',True))
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)/'runs'
        self.root.mkdir()
        self.wfd,self.me=plan()[2:4]

    def simulate(self,queue,ids,damage=lambda e:None):
        def execute(r):
            n=next(it)
            e=fixture(self.root,r,n)
            damage(e)
            if n==649003:
                raise subprocess.CalledProcessError(1,['docker','start','-a','fixture'])
        it=iter(ids)
        with patch.object(batch,'execute',execute),patch('batch.time.sleep'),contextlib.redirect_stdout(io.StringIO()):
            batch.schedule(self.root,queue)

    def test_retry_and_outcomes(self):
        queue=[self.wfd,self.me]
        self.simulate(queue,[649003,649033,649004])
        done,pending=batch.inspect(self.root,queue,True)
        self.assertEqual(pending,[])
        self.assertEqual(done[0]['request'],retry(self.wfd))
        self.assertEqual([v['reason'] for v in done],['WALL_TIMEOUT','ALL_BLACKLISTED'])
        self.assertEqual([v['algorithm_outcome'] for v in done],['FAIL','FAIL'])
        self.assertEqual([v['endpoint'] for v in done],['FAIL','PASS'])
        self.assertTrue(done[1]['blacklisted'])
        self.assertEqual(done[1]['sensitivity'],'NOT_VERIFIED')
        (self.root/str(self.me['run_id'])/'episode/me.log').write_text('corrupt')
        with self.assertRaisesRegex(ValueError,'EVIDENCE'):
            batch.inspect(self.root,queue)

    def test_double(self):
        with self.assertRaisesRegex(ValueError,'DOUBLE_COLD'):
            self.simulate([self.wfd,self.me],[649003,649003])
        self.assertEqual(read(self.root.parent/'status.json')['state'],'HOLD')
        self.assertEqual(len(list(self.root.iterdir())),2)

    def test_partial(self):
        (self.root/str(self.wfd['run_id'])).mkdir()
        with self.assertRaisesRegex(ValueError,'UNRESOLVED'):
            batch.inspect(self.root,[self.wfd])

    def test_no_retry_after_attempt(self):
        def damage(e):
            with (e/'timeline.jsonl').open('a') as f:
                print('{"kind":"START_ATTEMPT"}',file=f)
        with self.assertRaisesRegex(ValueError,'START_UNCERTAIN'):
            self.simulate([self.wfd],[649003],damage)

    def test_no_action(self):
        with self.assertRaisesRegex(ValueError,'ACTION_UNCERTAIN'):
            self.simulate([self.wfd],[649003],lambda e:(e/'nav_diagnostic/navigate_status.jsonl').write_text('{}'))

    def test_residual(self):
        with self.assertRaisesRegex(ValueError,'CLEANUP'):
            self.simulate([self.wfd],[649003],lambda e:put(e/'cleanup.json',dict(failed=['benchmark'])))

    def test_observer(self):
        def damage(e):
            p=e/'nav_diagnostic/observer_status.json'
            put(p,dict(read(p),truncated=True))
        with self.assertRaisesRegex(ValueError,'OBSERVER'):
            self.simulate([self.wfd,self.me],[649033],damage)
        self.assertEqual(len(list(self.root.iterdir())),1)

    def test_hang(self):
        with patch.object(batch,'execute',side_effect=subprocess.TimeoutExpired('docker',1300)):
            with self.assertRaises(subprocess.TimeoutExpired):
                batch.schedule(self.root,[self.wfd])
        self.assertEqual(read(self.root.parent/'status.json')['state'],'HOLD')

    def test_success(self):
        r=plan()[5]
        self.simulate([r],[649006])
        self.assertEqual(batch.inspect(self.root,[r])[0][0]['endpoint'],'PASS')
        self.assertEqual(endpoint('PASS',98.999,True),'FAIL')
        self.assertEqual(endpoint('NOT_VERIFIED',100,True),'NOT_VERIFIED')

    def test_loss(self):
        def damage(e):
            p=e/'nav_diagnostic/observer_status.json'
            put(p,dict(read(p),dropped_count=1))
        with self.assertRaisesRegex(ValueError,'OBSERVER'):
            self.simulate([self.wfd],[649033],damage)

    def test_recovery_success(self):
        r=plan()[5]
        self.simulate([r],[649003,649006])
        done,pending=batch.inspect(self.root,[r])
        self.assertEqual(done[0]['request']['recovery_of'],r['run_id'])
        self.assertEqual(pending,[])

    def test_early_timeout(self):
        def damage(e):
            t=rows(e/'timeline.jsonl')
            stamp=next(x['monotonic_ns'] for x in t if x['kind']=='START_ATTEMPT')
            next(x for x in t if x['kind']=='END')['monotonic_ns']=stamp+1
            (e/'timeline.jsonl').write_text(''.join(json.dumps(x)+'\n' for x in t))
        with self.assertRaisesRegex(ValueError,'EARLY_TIMEOUT'):
            self.simulate([self.wfd],[649033],damage)
