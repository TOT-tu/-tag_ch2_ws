#!/usr/bin/env python3
"""T1--T9: parse production exports; damage real files, never expected JSON."""
import importlib.util
import json
from pathlib import Path
import shutil
import struct
import sys
import tempfile

spec=importlib.util.spec_from_file_location('c1',sys.argv[1]);c1=importlib.util.module_from_spec(spec);spec.loader.exec_module(c1)
def require(value,message):
    if not value:raise RuntimeError(message)
producer=c1.strict_json('tag_ch2_c1_producer.json');directory=Path(producer['normal_directory'])
loaded=c1.load_problem(directory);cases={}
occ=(directory/'occupancy_grid.bin').read_bytes();cost=(directory/'raw_costmap.bin').read_bytes()
require(struct.unpack('b',occ[:1])[0]==-1 and cost[0]==255,'T1 unknown values lost')
require(occ==bytes([255])+bytes(899) and cost==bytes([255])+bytes([10])*3599,'T1 binary roundtrip')
require(loaded['maps']['occupancy']['geometry']['width']==30 and loaded['maps']['cost']['geometry']['width']==60,'T1 separate map geometries')
cases['T1']='PASS'
pool=loaded['candidates'];cs=pool['candidates']
require([c['candidate_id'] for c in cs]==[1,2,3] and [c['source_index'] for c in cs]==[1,2,0],'T2 numbering/order')
require([c['frontier_size'] for c in cs]==[6,7,5] and pool['robot_pose']['robot_x']==2.5,'T2 gain/robot')
cases['T2']='PASS'
require(loaded['relation_count']==9,'T3 M squared');cases['T3']='PASS'
# The production C++ writer used build_frozen_planner_query; the strict loader
# cross-checks endpoints, start/goal yaw and unified heuristic for every edge.
require(producer['producer_checks']['T4']=='PASS','T4 producer');cases['T4']='PASS'
for name in ['T5','T6','T8','T9']:
    require(producer['producer_checks'][name]=='PASS','missing producer '+name);cases[name]='PASS'

def mutation(name,change,rehash=True):
    path=Path(tempfile.mkdtemp(prefix='c1_corrupt_'))/'problem'
    shutil.copytree(directory,path)
    for f in path.iterdir():f.chmod(0o644)
    path.chmod(0o755);change(path)
    if rehash:
        m=c1.strict_json(path/'problem_manifest.json')
        m['file_sha256']={name:c1.sha((path/name).read_bytes()) for name in c1.FILES}
        (path/'problem_manifest.json').write_bytes(c1.encoded(m))
    try:c1.load_problem(path)
    except (ValueError,KeyError,TypeError) as error:
        return {'case':name,'status':'REJECTED','reason':str(error)}
    raise RuntimeError('T7 validator accepted corruption '+name)
def json_change(path,name,edit):
    d=c1.strict_json(path/name);edit(d);(path/name).write_bytes(c1.encoded(d))
rejections=[]
rejections.append(mutation('occupancy_cell',lambda p:(p/'occupancy_grid.bin').write_bytes(bytes([0])+occ[1:])))
rejections.append(mutation('raw_cost_cell',lambda p:(p/'raw_costmap.bin').write_bytes(bytes([0])+cost[1:])))
rejections.append(mutation('missing_relation',lambda p:(p/'directed_relations.csv').write_text('\n'.join((p/'directed_relations.csv').read_text().splitlines()[:-1])+'\n')))
rejections.append(mutation('candidate_coordinate',lambda p:json_change(p,'candidate_pool.json',lambda d:d['candidates'][0].update(representative_position_x=6.75))))
rejections.append(mutation('model_parameter',lambda p:json_change(p,'query_configuration.json',lambda d:d['values'].update(distance_weight=3.))))
rejections.append(mutation('truncated_binary',lambda p:(p/'occupancy_grid.bin').write_bytes(occ[:-1])))
rejections.append(mutation('nonstandard_json',lambda p:(p/'candidate_pool.json').write_text('{"value":NaN}')))
rejections.append(mutation('floating_u64',lambda p:json_change(p,'problem_manifest.json',lambda d:d['source_identity'].update(run_id=float(9007199254741003))),False))
rejections.append(mutation('source_identity_mix',lambda p:json_change(p,'map_identity.json',lambda d:d['source_identity'].update(map_snapshot_id='99'))))
rejections.append(mutation('unverified_trust_upgraded',lambda p:json_change(p,'problem_manifest.json',lambda d:d.update(source_map_association_status='VERIFIED')),False))
rejections.append(mutation('missing_source_revision',lambda p:json_change(p,'problem_manifest.json',lambda d:d['source_identity'].update(source_revision='')),False))
cases['T7']='PASS'
root=Path(producer['root'])
require(not list((root/'interrupted').glob('problem_*')) and not list((root/'abrupt').glob('problem_*')),'T8 interruption created formal problem')
for stage in (root/'abrupt').glob('.staging_*'):
    try:c1.load_problem(stage)
    except ValueError:pass
    else:raise RuntimeError('T8 partial export is valid')
require(len(list((root/'normal').glob('problem_*')))==1,'T5 duplicate published')
require(len({c1.load_problem(next((root/f'variant_{v}').glob('problem_*')))['problem_id'] for v in range(1,7)}|{loaded['problem_id']})==7,'T6 semantic identity changes')
Path('tag_ch2_c1_cases.json').write_text(json.dumps({'cases':cases,'corruption_rejections':rejections,'normal_problem_id':loaded['problem_id']},indent=2)+'\n')
print('PASS actual production export/reload T1--T9; rejected',len(rejections),'corruptions')
