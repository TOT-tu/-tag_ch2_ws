"""Serial V645 pilots. No automatic resume after a hard fault."""
from pathlib import Path
import os, sys, time, subprocess as sp, shutil, json
W=Path.cwd()
assert __debug__ and W==Path.home()/'TAG_CH2_V645'
sys.path.insert(0,str(W/'runner'))
from scripts.e2.v641_pilot import cold, reference, REFERENCES, row_for
def gate():
    assert not sp.check_output(['docker','ps','-q'])
    for repo in ['source','explorer','runner']:
        assert not sp.check_output(['git','-C',repo,'status','--porcelain'])
    assert sp.check_output(['git','-C','runner','rev-parse','HEAD'])==Path('batch.sha').read_bytes()
    sp.run(['sha256sum','--quiet','-c','deployment.sha256','install.sha256'],check=True)
    for n,idx in REFERENCES.items():
        r=row_for(idx)
        args=[n,r['scene_id'],r['start_alias'],r['repetition'],r['seed']]
        assert reference(*args)==idx
        try:reference(*args[:-1],r['seed']+1)
        except ValueError as ex:assert str(ex)=='V645_PAIR'
        else:raise AssertionError('wrong seed accepted')
    print('gate verified',len(REFERENCES),flush=True)
def one(n):
    if shutil.disk_usage('.').free<10*1024**3:raise RuntimeError('DISK')
    start=time.monotonic()
    with open(f'{n}.audit','x') as out:
        rc=sp.call([sys.executable,'-B','runner/docs/chapter2/v641/pilot.py','run',str(n)],
            stdout=out,stderr=sp.STDOUT,env=dict(os.environ,PYTHONPATH=str(W/'runner')))
    wall=time.monotonic()-start
    Path(f'{n}.wall').write_text(str(wall))
    assert not sp.check_output(['docker','ps','-aq','--filter',f'name=_{n}'])
    assert 'absent_verified=true' in Path(f'runs/{n}.cleanup.txt').read_text()
    print(n,rc,round(wall,2),flush=True)
    return rc
gate()
if sys.argv[1:]==['test']:
    assert not cold(Path('../TAG_CH2_V641/runs'),641001)
    assert cold(Path('../TAG_CH2_V641/runs'),641002)
elif sys.argv[1:]==['run']:
    for n in range(645001,645011):
        if n==645006:gate()
        if n!=645001:time.sleep(20)
        if one(n):
            if os.environ.get('ALLOW_COLD')!='1' or not cold(Path('runs'),n):sys.exit(78)
            time.sleep(20)
            if one(n+10):sys.exit(78)
else:sys.exit(2)
