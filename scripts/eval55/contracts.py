import csv
import json
from pathlib import Path

D = Path(__file__).resolve().parent
DOC = D.parents[1]/'docs/chapter2'
BASE = D.parent/'eval49'
IMAGE = 'sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59'

def read(path):
    return json.loads(path.read_bytes())

def require(condition, reason):
    if not condition:
        raise ValueError(reason)

CONFIG = read(BASE/'methods.json')
native = CONFIG['methods']['JDA']

def variant(m,h,budget):
    return dict(native,online=dict(max_candidates=m,planning_horizon=h,
                query_budget=m*m,full_plancost_episode_query_budget=budget))

METHODS=CONFIG['methods']={
    'JDA_M2H2':variant(2,2,450),
    'JDA_M6H4':variant(6,4,900),
    'JDA_M8H6':variant(8,6,1500),
}
# Historical reference IDs are metadata only.
BLOCKS=[
    ('C1-N1',650016,'ABC'),('C1-N2',650038,'BCA'),('C1-N3',650061,'CAB'),
    ('B2-N1',650018,'CBA'),('B2-N2',650041,'ACB'),('B2-N3',650067,'BAC'),
]

def limits(r):
    return CONFIG['scenes'][r['scene']]

def plan(scene=None,block=None):
    with (BASE/'formal.csv').open() as f:
        refs={650001+i:r for i,r in enumerate(csv.DictReader(f))}
    rows=[]
    codes=dict(zip('ABC',METHODS))
    for i,(name,ref,seq) in enumerate(BLOCKS):
        b=refs[ref]
        require(b['block']==name and b['method']=='JDA','REFERENCE')
        if scene not in (None,b['scene']) or block not in (None,name,'V655_ALL'):
            continue
        for order,key in enumerate(seq,1):
            n=655000+i*3+order
            m=codes[key]
            rows.append(dict(b,order=str(order),method=m,status='MH_18',run_id=n,
                        slot=n,seed=int(b['seed']),episode_id=f'CH2_V655_{m}_{n}'))
    require(rows,'EMPTY_SELECTION')
    return rows

def retry(r):
    require(r['slot']==r['run_id'],'RETRY_LIMIT')
    n=r['slot']+100
    return dict(r,run_id=n,recovery_of=r['slot'],episode_id=f"CH2_V655_{r['method']}_{n}")

def validate_request(r):
    require(any(r==s or r==retry(s) for s in plan()),'NOT_AUTHORIZED')
    cfg=read(D.parent/'e2/config'/f"{r['scene']}_multistart_starts.json")
    require(cfg['benchmark_image_id']==IMAGE and r['start'] in cfg['starts'],'IMAGE_OR_START')
    return cfg
