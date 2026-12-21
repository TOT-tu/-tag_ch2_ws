"""One authorized C0 cohort. Failed exploration never creates a success receipt."""
import fcntl
import time
from batch import RUNS, WORK, preflight, run
from benchmark_review import review
from contracts import read, require, remaining_trials
from shutdown import exits


def prior(root):
    me,wfd,*trials = remaining_trials()
    for r in (me,wfd):
        folder = root/str(r['run_id'])
        e = folder/'episode'
        check = review(folder)
        require(check['request']==r and check['stop']==1 and check['removed']=='exited'
                and all(x['code']==0 and x['empty'] for x in check['reaped']),'PRIOR')
        obs = read(e/'nav_diagnostic/observer_status.json')
        require(obs['status']=='PASS' and obs['flush_complete'] and not obs['truncated']
                and not obs['costmap_truncated'] and obs['dropped_count']==0,'OBSERVER')
        if r==me:
            require(check['end']==['ALL_BLACKLISTED'] and check['blacklist']['success'] is False
                    and check['terminal_counts']=={4:2,5:1,6:15},'ME')
            exits(e)
        else:
            require(check['terminal_counts']=={4:6,5:1} and check['actions'][-1]['status']==5
                    and check['boundaries']==['EXPLORATION_STARTED'] and
                    (folder/'container.log').read_text().strip().endswith('ValueError: WALL_TIMEOUT'),'TIMEOUT')
            exits(e,timeout=True)
    require([r['run_id'] for r in trials]==list(range(649005,649009))
            and all(r['scene']=='corridor' and not (root/str(r['run_id'])).exists() for r in trials),'COHORT')
    return trials


def main():
    with (WORK/'batch.lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        cohort = prior(RUNS)
        preflight(cohort)
        for i,r in enumerate(cohort):
            if i:
                time.sleep(20)
            try:
                run(r)
            except ValueError as err:
                if str(err)!='NOT_EXHAUSTED' or r['method']!='ME':
                    raise
                failure = read(RUNS/str(r['run_id'])/'blacklist.json')
                require(failure['success'] is False and failure['metrics']['request']==r and
                        failure['metrics']['reason']=='ALL_BLACKLISTED' and failure['metrics']['clean'],'BLACKLIST')
                print(failure,flush=True)


if __name__=='__main__':
    main()
