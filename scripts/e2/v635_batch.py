"""Read frozen rows only. Run one explicit range, never retry or rewrite runner output."""
import argparse
import fcntl
import json
import os
from pathlib import Path
import subprocess as sp
import sys
import time
from scripts.e2.formal_slot import row_for
from scripts.e2.tag_ch2_simple_map_coverage_evaluator import evaluate_episode
from scripts.e2.v635_calibrate import grade, read

TOOLS = Path(__file__).resolve().parent/'v635'
WORK = Path.home()/'TAG_CH2_V635'
DEP = Path.home()/'TAG_CH2_V634A'


def rows(first,last):
    if not 1 <= first <= last <= 60 or last-first>=5:
        raise ValueError('range')
    items = [row_for(n) for n in range(first,last+1)]
    if len({r['block_id'] for r in items}) != 1:
        raise ValueError('block')
    return items


def command(r):
    p = Path(r['evidence_path'])
    return ['bash',str(TOOLS/'one.sh'),p.name.rsplit('_',1)[0],str(r['formal_run_id']),
            '--real-execution-authorized','--formal-slot',str(r['plan_index']),
            '--seed',str(r['seed']),'--deployment',str(DEP/'deploy'),
            '--run-id',str(r['formal_run_id']),'--repetition',str(r['repetition']),
            '--scene',r['scene_id'],'--start',r['start_alias'],'--evidence',str(p),
            '--algorithm',r['algorithm_cli'],'--plan-key',r['plan_key']]


def classify(rc, blocked, result):
    if result['fixed_roi_metric_status']!='PASS' or result['seed_evidence']['status']!='GAZEBO_CLI_CONFIRMED':
        raise ValueError('missing evidence')
    qual = result['formal_coverage_qualification']
    if qual=='NOT_VERIFIED' and result['landmarks']['status']=='NOT_VERIFIED':
        if (rc,blocked)!=(78,'HOLD_FORMAL_COVERAGE_UNVERIFIED'):
            raise ValueError('mixed HOLD')
    elif (rc,blocked,qual)!=(0,'','FIXED_ROI_METRIC_QUALIFIED'):
        raise ValueError('runner failure')
    return dict(original=qual, rc=rc, supplemental=grade(result['landmarks']))


def review(r):
    p = Path(r['evidence_path'])
    name = p.name if r['formal_run_id']==635061 else p.name.rsplit('_',1)[0]
    e = p/'episode'
    if int(Path(name+'.watchrc').read_text()) or read(p.with_suffix('.runtime_environment_comparison.json'))['pass'] is not True:
        raise ValueError('runtime')
    if json.loads(Path(name+'.live').read_text().splitlines()[0])['actual']!='rmw_fastrtps_cpp':
        raise ValueError('rmw')
    if 'absent_verified=true' not in p.with_suffix('.cleanup.txt').read_text():
        raise ValueError('cleanup')
    for script,args in [('formal',[str(r['plan_index'])]),('check',[p.name]),('trace',[p.name]),
                        ('snapshots',[p]),('reason',[p]),('bridge',[Path('runs')/p.name]+
                        ([] if Path(p.name+'.flush.json').exists() else ['--capture']))]:
        if script=='bridge':
            args.extend(['--recovered',str(navigation['nav_aborted_count'])])
        out = sp.check_output([sys.executable,'-B',TOOLS/(script+'.py'),*args],text=True)
        print(out,end='')
        if script=='formal':
            navigation=json.loads(out.splitlines()[-1])
        if script=='bridge':
            shutdown=out.split()[1]
    sp.run([sys.executable,'-B',DEP/'source/scripts/e1/readiness_responses.py',e],check=True)
    result = evaluate_episode(e,scene=r['scene_id'],start=r['start_name'])
    if result != read(p.with_suffix('.coverage_evaluation.json')):
        raise ValueError('replay mismatch')
    block = p.with_suffix('.blocked')
    return dict(episode_status="SUCCESS",shutdown=shutdown,**navigation, **classify(int(Path(name+'.rc').read_text()),block.read_text().strip() if block.exists() else '',result))


def sequence(items,run,sleep=time.sleep):
    for i,r in enumerate(items):
        if i:
            sleep(20)
        run(r)


def execute(r):
    name = str(r['formal_run_id'])
    with open(name+'.v635a.json','x') as receipt:
        cmd = command(r)
        print(cmd,flush=True)
        sp.run(cmd,check=True)
        verdict = review(r)
        print(name, verdict,flush=True)
        json.dump(dict(command=cmd,**verdict),receipt)


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('first',type=int)
    parser.add_argument('last',type=int)
    mode=parser.add_mutually_exclusive_group()
    mode.add_argument('--execute',action='store_true')
    mode.add_argument('--review',action='store_true')
    parser.add_argument('--recover-635015',action='store_true')
    args=parser.parse_args()
    items=rows(args.first,args.last)
    if args.recover_635015:
        if (args.first,args.last)!=(15,15):
            parser.error('Recovery applies only to row 15')
        items=[row_for(61)]
    os.chdir(WORK)
    if args.execute:
        with open('.batch.lock','a') as lock:
            fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
            sp.run(['bash',TOOLS/'env'],check=True)
            sequence(items,execute)
    else:
        for r in items:
            print(review(r) if args.review else command(r))
