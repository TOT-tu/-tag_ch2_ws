import run
from contracts import *
from transport import RUNS,flags
from scripts.e1 import prestart_parameter_gate as gate
from collections import Counter

rows=plan()
assert RUNS.resolve()==Path.home()/'TAG_CH2_V653/runs'
assert {x['run_id'] for x in rows}==set(range(653001,653049))
for scene in CONFIG['scenes']:
    g=plan(scene)
    assert len(g)==24
    assert set(Counter((x['start'],x['order'],x['method']) for x in g).values())=={2}
for x in rows:
    validate_request(x)
    validate_request(retry(x))
    try:retry(retry(x))
    except ValueError as err:assert str(err)=='RETRY_LIMIT'
    else:raise AssertionError()
    assert not any('V650' in v for v in flags(x,RUNS/str(x['run_id'])))
    spec=METHODS[x['method']]
    assert limits(x)==dict(nav_limit=100,wall_s=600)
    shared=read(DOC/'v647/release.json')['shared_parameters']
    for node,params in shared.items():
        params.update(spec['online' if node.startswith('/tag') else 'explorer'])
        assert params['tag_ch2_selection_strategy']==spec['online']['tag_ch2_selection_strategy']
        checks=[gate._spec(k,v) for k,v in params.items()]
        actual={s.name:(s.ros_type,s.value) for s in checks}
        assert all(t['status']=='PASS' for t in gate.compare_parameters(checks,actual))
        for key in params:
            assert sum(t['status']=='FAIL' for t in gate.compare_parameters(checks,{k:v for k,v in actual.items() if k!=key}))==1
    p=shared['/tag_ch2_online_decision_node']
    assert p['planning_horizon']==p['max_candidates']==4 and p['full_plancost_episode_query_budget']==450
    assert not p['da_direction_gate'] and p['path_tangent']==p['reverse_guard']==(x['method']!='P_DP')
print('PASS matrix, recovery, isolation, parameter omissions')
