import run
from contracts import *
from transport import RUNS,flags
from scripts.e1 import prestart_parameter_gate as gate
from collections import Counter

rows=plan()
assert rows==plan(block='V655_ALL')==plan('corridor')+plan('bookstore')
assert RUNS.resolve()==Path.home()/'TAG_CH2_V655/runs'
assert [x['run_id'] for x in rows]==list(range(655001,655019))
assert [retry(x)['run_id'] for x in rows]==list(range(655101,655119))
assert [x['seed'] for x in rows[::3]]==[20264804,20264810,20264816,20264805,20264811,20264817]
for scene,start in [('corridor','C1'),('bookstore','S2')]:
    g=plan(scene)
    assert len(g)==9 and all(x['start']==start for x in g)
    assert len(Counter((x['order'],x['method']) for x in g))==9
assert len(set(tuple(r['method'] for r in rows[i:i+3]) for i in range(0,18,3)))==6
for x in rows:
    validate_request(x)
    validate_request(retry(x))
    try:retry(retry(x))
    except ValueError as err:assert str(err)=='RETRY_LIMIT'
    else:raise AssertionError()
    for change in [dict(run_id=650018),dict(slot=653001),dict(method='JDA'),dict(seed=0)]:
        try:validate_request(dict(x,**change))
        except ValueError as err:assert str(err)=='NOT_AUTHORIZED'
        else:raise AssertionError()
    assert not any('V650' in v or 'V653' in v for v in flags(x,RUNS/str(x['run_id'])))
    spec=METHODS[x['method']]
    assert limits(x)==dict(nav_limit=100,wall_s=600) and CONFIG['p95_m']==.2
    p=read(DOC/'v647/release.json')['shared_parameters']['/tag_ch2_online_decision_node']
    p.update(spec['online'])
    assert (p['max_candidates'],p['planning_horizon'],p['query_budget'],p['full_plancost_episode_query_budget'])=={
        'JDA_M2H2':(2,2,4,450),'JDA_M6H4':(6,4,36,900),'JDA_M8H6':(8,6,64,1500)}[x['method']]
    assert (p['episode_query_budget'],p['dp_budget'],p['query_deadline_s'],p['decision_cycle_duration_s'])==(450,32,10,24)
    assert p['da_direction_gate'] and p['path_tangent'] and p['reverse_guard']
    checks=[gate._spec(k,v) for k,v in p.items()]
    actual={s.name:(s.ros_type,s.value) for s in checks}
    assert all(t['status']=='PASS' for t in gate.compare_parameters(checks,actual))
    for key in p:
        assert sum(t['status']=='FAIL' for t in gate.compare_parameters(checks,{k:v for k,v in actual.items() if k!=key}))==1
    for key in spec['online']:
        bad=dict(actual);bad[key]=('integer',0)
        assert sum(t['status']=='FAIL' for t in gate.compare_parameters(checks,bad))==1
print('PASS 18 slots, 18 recoveries, balance, isolation, parameter mapping and rejection')
