"""Validate the static freeze and the independent engineering calibration samples."""
from pathlib import Path
import json,hashlib
from scripts.e2.scene_start_audit import calibrate
from scripts.e2.make_multistart_plan_preview import BLOCKS, METHODS
from scripts.e2.tag_ch2_simple_map_coverage_evaluator import evaluate_episode
if not __debug__:
    raise RuntimeError('assertions required')
folder=Path(__file__).resolve().parent
def read(p):
    return json.loads(p.read_bytes())
def records(p):
    return [json.loads(l) for l in p.read_text().splitlines()]
lock=read(folder/'lock.json')
for p,h in lock['hashes'].items():
    assert hashlib.sha256(Path(p).read_bytes()).hexdigest()==h
assert hashlib.sha256((folder/'plan.jsonl').read_bytes()).hexdigest()==lock['plan_sha256']
rows=records(folder/'plan.jsonl')
assert len(rows)==60 and len(set(r['plan_key'] for r in rows))==60
checks=records(folder/'30_method_results.jsonl')
assert len(checks)==30
assert {(r['start_alias'],r['method']) for r in checks}=={(r['start_alias'],r['method']) for r in rows}
for check in checks:
    assert check['static_gate_status']=='PASS_STATIC' and check['e1_invoked']
    assert check['e2_e1_preflight_status']==check['offline_result_status']=='PASS'
    assert check['action_submission_count']==check['explorer_start_count']==0
for i,(alias,rep,order) in enumerate(BLOCKS):
    block=rows[i*5:i*5+5]
    assert tuple(r['method'] for r in block)==order
    for r in block:
        assert r['start_alias']==alias and r['repetition']==rep and r['seed']==20263401+i
        assert r['execution_status']=='NOT_RUN'
        assert r['strategy']==METHODS[r['method']][2]
        assert sum(r['parameters'].values())==(44 if r['method']=='O' else 86)
print('PASS static plan and offline chain, production runs 0')
for scene in ('bookstore','corridor'):
    report,_=calibrate(scene)
    assert report['cells']==lock['roi_cells'][scene]
    print(scene,report['cells'],report['mask_sha256'])
for key in ('../TAG_CH2_V633O_endpoint/runs/B2O_87068','runs/B1J_87071','runs/C1J_87072'):
    p=Path(key)
    req=read(p/'episode/episode_request.json')
    assert req['engineering_pilot'] and req['formal_episode_admission']=='NOT_ADMITTED'
    scene=req['scene_id']
    result=evaluate_episode(p/'episode',scene=scene,start=req['start_name'])
    assert result['formal_coverage_qualification']=='NOT_VERIFIED'
    samples={r['name']:r for r in result['snapshots']}
    rates=[]
    for i in (30,60):
        snap=samples[f'intermediate_{i}s']
        known=snap['roi_known_free_cells']+snap['roi_known_occupied_cells']
        rates.append(100*known/lock['roi_cells'][scene])
    assert max(rates)>=lock['common_coverage_pct']
    print(key,'30/60s',*[round(x,4) for x in rates])
