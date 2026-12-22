import csv
import json
from pathlib import Path

D = Path(__file__).resolve().parent
DOC = D.parents[1]/'docs/chapter2'
IMAGE = 'sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59'


def read(path):
    return json.loads(path.read_bytes())


def require(condition, reason):
    if not condition:
        raise ValueError(reason)



CONFIG = read(D/'methods.json')
METHODS = CONFIG['methods']


def limits(r):
    return CONFIG['scenes'][r['scene']]


def plan(scene=None,block=None):
    with (D/'formal.csv').open() as f:
        rows = list(csv.DictReader(f))
    require(len(rows)==96 and len({(r['block'],r['method']) for r in rows})==96,'PLAN')
    selected = []
    for i,r in enumerate(rows):
        n = 650001+i
        spec = METHODS[r['method']]
        require(r['status']=='FORMAL_96' and int(r['order'])==i%4+1 and
                int(r['seed'])==20264801+i//4,'ORDER')
        r.update(run_id=n,slot=n,seed=int(r['seed']),episode_id=f"CH2_V650_{r['method']}_{n}")
        if 'implementation' in spec:
            r['implementation'] = spec['implementation']
        if (scene is None or scene==r['scene']) and (block is None or block==r['block']):
            selected.append(r)
    require(selected,'EMPTY_SELECTION')
    return selected


def retry(r):
    require(r['slot']==r['run_id'],'RETRY_LIMIT')
    n = r['slot']+100
    return dict(r,run_id=n,recovery_of=r['slot'],episode_id=f"CH2_V650_{r['method']}_{n}")


def validate_request(r):
    require(any(r==s or r==retry(s) for s in plan()),'NOT_AUTHORIZED')
    cfg = read(D.parent/'e2/config'/f"{r['scene']}_multistart_starts.json")
    require(cfg['benchmark_image_id']==IMAGE and r['start'] in cfg['starts'],'IMAGE_OR_START')
    return cfg
