import concurrent.futures as cf
import json,sys,subprocess as sp,time,shutil,os
from pathlib import Path
sys.path.insert(0,str(Path('runner').resolve()))
from scripts.e2.v641_pilot import cold,reference,REFERENCES,row_for
root=Path('runs')
def policy(ok,clean,retryable,prior,second):
    if not clean or (not ok and (prior or second)):return 'STOP'
    if ok:return 'NEXT'
    return 'RETRY' if retryable else 'HOLD'
def one(n):
    if shutil.disk_usage('.').free<10*1024**3:raise RuntimeError('DISK')
    name=str(n)
    start=time.monotonic()
    with open(name+'.audit','x') as out:
        rc=sp.call([sys.executable,'-B','runner/docs/chapter2/v641/pilot.py','run',name],stdout=out,stderr=sp.STDOUT,env=dict(os.environ,PYTHONPATH=str(Path('runner').resolve())))
    wall=time.monotonic()-start
    Path(name+'.wall').write_text(str(wall))
    p=root/name
    clean='absent_verified=true' in p.with_suffix('.cleanup.txt').read_text() and not sp.check_output(['docker','ps','-aq','--filter','name=_'+name])
    retry=rc!=0 and clean and cold(root,n)
    if rc and not retry:
        sp.run([sys.executable,'-B','runner/scripts/e2/v635/trace.py',name],check=True)
    print(n,rc,wall,clean,retry,flush=True)
    return rc==0,clean,retry
def batch(ids,workers=2):
    assert __debug__ and ids and len(ids)<=5 and workers in (1,2) and len(set(ids))==len(ids) and all(642001<=n<=642005 for n in ids)
    assert not sp.check_output(['docker','ps','-q'])
    assert not sp.check_output(['git','-C','runner','status','--porcelain'])
    sp.run(['sha256sum','--quiet','-c','deployment.sha256','install.sha256'],cwd='../TAG_CH2_V641',check=True)
    prior=False
    with cf.ThreadPoolExecutor(workers) as pool:
        while ids:
            tasks={pool.submit(one,n):n for n in ids[:workers]}
            ids=ids[workers:]
            for f in cf.as_completed(tasks):
                n=tasks[f]
                ok,clean,retry=f.result()
                action=policy(ok,clean,retry,prior,n>642010)
                print(n,action,flush=True)
                if action=='STOP':raise RuntimeError('STOP')
                prior=not ok
                if action=='RETRY':ids.insert(0,n+10)
if __name__=='__main__':
    if sys.argv[1:]==['test']:
        assert cold(Path.home()/'TAG_CH2_V641/runs',641002)
        assert not cold(Path.home()/'TAG_CH2_V641/runs',641001)
        assert [policy(*x) for x in [(1,1,0,1,0),(0,1,1,0,0),(0,1,1,1,0),(0,1,1,0,1),(0,1,0,0,0),(1,0,0,0,0)]]==['NEXT','RETRY','STOP','STOP','HOLD','STOP']
        for n,i in REFERENCES.items():
            r=row_for(i)
            a=n,r['scene_id'],r['start_alias'],r['repetition']
            assert reference(*a,r['seed'])==i
            try:reference(*a,0)
            except ValueError as err:assert str(err)=='V642_PAIR'
            else:raise AssertionError
        print('policy and identities OK')
    elif sys.argv[1:2]==["serial"]:batch(list(map(int,sys.argv[2:])),1)
    else:batch(list(map(int,sys.argv[1:])))
