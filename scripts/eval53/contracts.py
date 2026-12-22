"""V6.53 paired ablation cohort, derived from the frozen 96-slot design."""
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

def variant(strategy,direction):
    return dict(native,explorer=dict(tag_ch2_selection_strategy=strategy),
                online=dict(tag_ch2_selection_strategy=strategy,da_direction_gate=False,
                            path_tangent=direction,reverse_guard=direction))

METHODS = CONFIG['methods'] = {
    'J_NODA':variant('FULL_PLANCOST_DIRECTION_V1',True),
    'P_DP':variant('FULL_PLANCOST_DP_V1',False),
}

def limits(r):
    return CONFIG['scenes'][r['scene']]

def plan(scene=None,block=None):
    with (BASE/'formal.csv').open() as f:
        blocks=[r for r in csv.DictReader(f) if r['method']=='JDA']
    require([int(r['seed']) for r in blocks]==list(range(20264801,20264825)),'SEEDS')
    rows=[]
    for i,b in enumerate(blocks):
        methods=list(METHODS)
        if i//6%2:
            methods.reverse()
        for order,m in enumerate(methods,1):
            n=653000+i*2+order
            if scene in (None,b['scene']) and block in (None,b['block']):
                rows.append(dict(b,order=str(order),method=m,status='ABLATION_48',run_id=n,
                                 slot=n,seed=int(b['seed']),episode_id=f'CH2_V653_{m}_{n}'))
    require(rows,'EMPTY_SELECTION')
    return rows

def retry(r):
    require(r['slot']==r['run_id'],'RETRY_LIMIT')
    n=r['slot']+100
    return dict(r,run_id=n,recovery_of=r['slot'],episode_id=f"CH2_V653_{r['method']}_{n}")

def validate_request(r):
    require(any(r==s or r==retry(s) for s in plan()),'NOT_AUTHORIZED')
    cfg=read(D.parent/'e2/config'/f"{r['scene']}_multistart_starts.json")
    require(cfg['benchmark_image_id']==IMAGE and r['start'] in cfg['starts'],'IMAGE_OR_START')
    return cfg
