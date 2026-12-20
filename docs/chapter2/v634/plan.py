"""Generate the V6.34 locked schedule from frozen checkouts. Never reserve or run a row."""
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

from scripts.c4.check_and_reserve_run_identity import DEFAULT_REGISTRY, reserve
from scripts.e2.make_multistart_plan_preview import build_preview
from scripts.e2.multistart_contract import bind_episode_identity, identity_contract_error
from scripts.e2.validate_ch2_formal_bookstore import validate

if not __debug__:
    raise RuntimeError('assertions required')
base = Path.cwd()
repo, exp = base / 'source', base / 'explorer'
alg = 'cb3ea6aee06488a8a37b9207ae150f184184e7b3'
explorer = '4f3ef6f4c329c3103f03750f5b693da1f17d2ed7'
for root, expected in [(repo, alg), (exp, explorer)]:
    assert subprocess.check_output(['git','-C',root,'rev-parse','HEAD'],text=True).strip() == expected
    assert not subprocess.check_output(['git','-C',root,'status','--porcelain'])
official = Path.home() / 'TAG_CH2_V635' / 'runs'
rows = build_preview(repo, official, 20263401)
initial = DEFAULT_REGISTRY.read_bytes()
seen = json.loads(initial)['reservations']
assert len(rows) == 60 and len(set(r['seed'] for r in rows)) == 12
def digest(data):
    return hashlib.sha256(data).hexdigest()
resources = {}
with tempfile.TemporaryDirectory() as tmp:
    registry = Path(tmp) / 'registry.json'
    registry.write_bytes(initial)
    for row in rows:
        n = 635000 + row['plan_index']
        scene, name = row['scene_id'], row['start_name']
        path = official / f"{row['block_id']}_{row['method']}_{n}"
        assert not path.is_symlink() and not path.exists() and not list(official.glob(path.name+'.*'))
        episode = 'CH2_FORMAL_' + row['algorithm_id'] + ('_corridor_' if scene == 'corridor' else '_') + name + '_' + str(n)
        assert not any(x.get('episode_id') == episode or x.get('output') == str(path) for x in seen)
        world = Path.home()/'autonomous-exploration-demo-benchmark/simulation/worlds'/scene/(scene+'.world')
        gate = validate(repo, exp, world, row['algorithm_cli'], row['strategy'], alg, explorer,
                        str(row['seed']), name, 0.0, scene, row['repetition'], row['plan_key'])
        assert gate['status']=='PASS_STATIC' and gate['algorithm_id']==row['algorithm_id']
        assert gate['start_alias']==row['start_alias'] and gate['endgame']==row['endgame']
        ident = bind_episode_identity(gate['start_identity'], algorithm_id=row['algorithm_id'],
            strategy=row['strategy'], repetition=row['repetition'], seed=row['seed'],
            plan_key=row['plan_key'], episode_id=episode, run_id=n, evidence_path=path)
        assert not identity_contract_error(ident)
        reserve(str(n), episode, path, registry, ident)
        row.update(formal_run_id=n, episode_id=episode, evidence_path=str(path),
                   identity_sha256=ident['identity_sha256'], seed_policy='fixed_block_record_only',
                   execution_status='NOT_RUN', parameters=gate['expected_parameter_counts'])
        resources[scene] = gate['resource_sha256']
    assert len(json.loads(registry.read_bytes())['reservations']) == len(seen)+60
assert DEFAULT_REGISTRY.read_bytes()==initial
for key in ('plan_key','formal_run_id','episode_id','identity_sha256','evidence_path'):
    assert len({x[key] for x in rows}) == 60
files = ['deploy/deployment_manifest.json','deployment.sha256','install.sha256',
         'source/scripts/e2/nav_stall_observer_bookstore_velocity_v1.json','source/scripts/e2/config/fastdds_udp.xml']
lock = dict(algorithm=alg, explorer=explorer, world_resources=resources,
    hashes={p:digest(Path(p).read_bytes()) for p in files}, registry_at_check=digest(initial),
    execution_authorized=False, planned=60, started=0, primary='explore_distance_m',
    roi_cells={'bookstore':39522,'corridor':28527}, common_coverage_pct=80,
    duration_s=600, max_navigation=100, attach_timeout_s=2100, return_retries_after_confirmed_abort=2,
    snapshot_limit=128, snapshot_bytes=41943040, formal_runtime_admission='NOT_VERIFIED')
plan = ''.join(json.dumps(row,sort_keys=True)+'\n' for row in rows)
lock['plan_sha256']=digest(plan.encode())
for file, text in [('plan.jsonl',plan),('lock.json',json.dumps(lock,sort_keys=True,indent=2)+'\n')]:
    out = Path('v634') / file
    if out.exists():
        assert out.read_text()==text
    else:
        out.write_text(text)
print('60 static gates and isolated reservations, unchanged production registry',lock['plan_sha256'])
import csv, io
from scripts.e2.run_60_slot_batch import PLAN, FIELDS, audit
with PLAN.open(encoding='utf-8-sig') as f:
    template=list(csv.DictReader(f))
out=io.StringIO()
writer=csv.DictWriter(out,fieldnames=FIELDS,lineterminator='\n')
writer.writeheader()
for record, item in zip(template,rows,strict=True):
    record.update(seed=item['seed'],plan_key=item['plan_key'],run_id=item['formal_run_id'],evidence=item['evidence_path'])
    writer.writerow(record)
target=Path('v634/slots.csv')
if target.exists():
    assert target.read_text()==out.getvalue()
else:
    target.write_text(out.getvalue())
audit_rows=audit(target)
assert len(audit_rows)==60 and all(r['identity']=='CHECKED' and not r['executable'] for r in audit_rows)
print('60 CSV slots checked, executable 0')
