from pathlib import Path
import json, csv, collections, statistics
p=Path('runs/B0J_87013/episode')
def load(n):return json.loads((p/(n+'.json')).read_bytes())
def rows(n):return list(csv.DictReader(open(n+'.csv')))
v=load('prestart_parameter_readback')
a={r['name']:r['actual_value'] for r in v['parameter_results']['/tag_ch2_online_decision_node']}
assert a['prepare_timeout_s']==5 and a['decision_cycle_duration_s']==24
assert load('gazebo_initial_entity_pose')['status']=='PASS'
assert load('nav_diagnostic/observer_performance')['dropped_count']==0
l=(p/'frontier_explorer.log').read_text()
g=rows('goals');assert len(g)==13 and [r['terminal'] for r in g]==['5']*11+['6','4']
assert l.count('Return-to-start goal accepted')==2
assert l.index('dispatch_id=12 NavigateToPose terminal_status=6')<l.index('dispatch_id=13 NavigateToPose goal accepted')<l.index('dispatch_id=13 NavigateToPose terminal_status=4')
assert l.count(' initial_now_ns=')==1
s=next(s for s in l.splitlines() if ' initial_now_ns=' in s)
assert all(q in s for q in ['current_dispatch=2 ','lead_ns=10000000 ','wait_us=1174 ','grid_ns=41390000000 now_ns=41390000000 tf_ns=41390000000','result=PASS'])
assert 'global costmap (cost=94)' in g[1]['cancel']
assert l.index(s)<l.index('PREEMPTION_EVALUATED dispatch_id=2 ')
print('dispatch 2 synced then blocked, 12 aborted, 13 succeeded')
for d in ['prior09/','prior11/','']:
 r=rows(d+'matrices');w=rows(d+'windows')
 z=[float(x['wall_s']) for x in w if all(r[i-1]['M']=='4' for i in range(int(x['first']),int(x['last'])+1))]
 print(d or '87013','all M4 windows',len(z),'mean',round(statistics.mean(z),4),'median',round(statistics.median(z),4))
print('observed wait sum ms',sum(float(r['wait_ms']) for r in rows('timing')))
