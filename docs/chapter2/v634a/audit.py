from pathlib import Path
from scripts.e2.formal_slot import row_for, verify_binding
from scripts.e2.validate_ch2_formal_bookstore import validate
from scripts.e2.multistart_contract import bind_episode_identity
from scripts.e2.run_60_slot_batch import audit
import hashlib,json
if not __debug__: raise RuntimeError
a,e=Path('freeze').read_text().splitlines()
repo=Path('source').resolve()
plan=repo/'docs/chapter2/v634'
assert len(audit(plan/'slots.csv'))==60
lock=json.loads((plan/'lock.json').read_bytes())
sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest()
assert sha(Path.home()/'TAG_CH2_RUN_ID_REGISTRY.json')==lock['registry_at_check']
for n in range(1,61):
 r=row_for(n)
 scene=r['scene_id']
 world=Path.home()/f'autonomous-exploration-demo-benchmark/simulation/worlds/{scene}/{scene}.world'
 gate=validate(repo,Path('explorer').resolve(),world,r['algorithm_cli'],r['strategy'],a,e,str(r['seed']),r['start_name'],0.,scene,r['repetition'],r['plan_key'])
 assert gate['status']=='PASS_STATIC' and gate['expected_parameter_counts']==r['parameters']
 ident=bind_episode_identity(gate['start_identity'],algorithm_id=gate['algorithm_id'],strategy=gate['strategy'],repetition=r['repetition'],seed=r['seed'],plan_key=gate['plan_key'],episode_id=r['episode_id'],run_id=r['formal_run_id'],evidence_path=Path(r['evidence_path']))
 assert verify_binding(n,ident,output='/evidence_parent/'+Path(r['evidence_path']).name+'/episode')==r
print('60/60 frozen production static gates, bound slots and output paths. Registry unchanged.')
lock.update(algorithm=a,explorer=e,seed_policy='Gazebo --seed requested, require launch evidence before Start, RNG state not verified',formal_runtime_admission='PER_EPISODE_PENDING',landmark_threshold_m=.15,min_landmarks=4,min_triangle_area_m2=4)
lock['hashes']={p:sha(p) for p in lock['hashes']}
assert sha(plan/'plan.jsonl')==lock['plan_sha256']
print(json.dumps(lock,sort_keys=True))
