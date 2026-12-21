"""Publish only the selected algorithm identity. Does not reserve or run slots."""
from pathlib import Path
import json, csv, statistics as st, hashlib, subprocess as sp
assert __debug__
D=Path(__file__).resolve().parent
def rows(name):return list(csv.DictReader((D/name).open()))
r=rows('comparison.csv'); b=rows('blocks.csv')
def select(m):return [x for x in r if x['method']==m]
current=select('V647'); prev=select('J-DA'); native=select('O4')
assert len(b)==len(current)==len(prev)==len(native)==5
assert len(set(x['block'] for x in b))==5
assert all([x['block'] for x in b]==[x['block'] for x in a] for a in (current,prev,native))
def mean(k):return st.mean(float(x[k]) for x in current)
checks=dict(first_return=all(int(x['first_return']) for x in current),
            no_repeat=not any(int(x['repeats']) for x in b),
            observed=any(int(x['confirmed']) for x in b),
            time=mean('total_s')<=96.66,
            distance=mean('explore_m')<=33 or all(float(x['explore_m'])<float(y['explore_m']) for x,y in zip(current,prev)),
            extreme=all(float(x['explore_m'])-float(y['explore_m'])<10 for x,y in zip(current,native)))
passed=all(checks.values())
root=Path.home()/('TAG_CH2_V647' if passed else 'TAG_CH2_V645')
winners=current if passed else prev
def git(repo,*a):return sp.check_output(['git','-C',root/repo,*a]).decode().strip()
src,exp=(root/'freeze').read_text().split()
runner=(root/'batch.sha').read_text().strip()
for repo,h in [('source',src),('explorer',exp),('runner',runner)]:
    assert git(repo,'rev-parse','HEAD')==h and not git(repo,'status','--porcelain')
sp.run(['sha256sum','--quiet','-c','deployment.sha256','install.sha256'],cwd=root,check=True)
parameters=[]
for x in winners:
    p=root/'runs'/x['id']/'episode'/'prestart_parameter_readback.json'
    z=json.loads(p.read_text())
    assert z['status']=='PASS' and z['parameter_spec_count']==90+int(passed)
    v={node:{e['name']:e['actual_value'] for e in entries if e['name'] not in
       ('episode_boundary_episode_id','ours_endgame_evidence_directory','output_directory')}
       for node,entries in z['parameter_results'].items()}
    assert all(e['status']=='PASS' and e['expected_value']==e['actual_value'] for group in z['parameter_results'].values() for e in group)
    a=v['/tag_ch2_online_decision_node']
    assert a['full_plancost_episode_query_budget']==450 and a['max_candidates']==a['planning_horizon']==4
    assert a['relative_cost_slack']==.1 and a['da_direction_gate'] and a['path_tangent'] and a['reverse_guard']
    assert not a['reserve_largest_frontier'] and a['candidate_gain_exponent']==0.
    assert v['/frontier_explorer'].get('early_zero_recheck',False) is passed
    parameters.append(v)
assert all(x==parameters[0] for x in parameters)
lock=dict(selected=winners[0]['method'],criteria_v647=checks,algorithm=src,explorer=exp,
          isolated_runner=runner,episodes=[x['id'] for x in winners],early_zero_recheck='enabled' if passed else 'absent',
          deployment=(root/'deployment.sha256').read_text().splitlines(),
          install_manifest_sha256=hashlib.sha256((root/'install.sha256').read_bytes()).hexdigest(),
          shared_parameters=parameters[0])
(D/'release.json').write_text(json.dumps(lock,indent=2,sort_keys=True)+'\n')
print(lock['selected'],checks)
