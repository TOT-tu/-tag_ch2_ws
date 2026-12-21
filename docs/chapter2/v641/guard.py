"""Verify in-band guard and reconstruct the unguarded winner on identical scores."""
from compare import D,W,j,save,math,csv
from tangent import tangent
out=[]
for row in csv.DictReader((D/'dispatch.csv').open()):
    if not row['id'].startswith('641'):continue
    d=j(W/'runs'/row['id']/'episode'/f"decision_{row['decision']}_traces.json")
    band=[s for s in d['first_goal_scores'] if s['in_cost_band']]
    chosen,=[s for s in band if s['first']==d['core_selected_first']]
    assert not chosen['reverse_excluded']
    used=chosen['tangent_used']
    paths={q['target']:q['first_metre'] for q in d['query_trace'] if q['source']==0}
    for x in band:
        assert x['tangent_used']==used
        if used:
            angle=tangent(paths[x['first']])
            assert abs(math.cos(angle-d['motion_heading_rad'])-x['direction_cos'])<.001
        if abs(x['direction_cos']+.5)>.0001:
            assert x['reverse_excluded']==(used and x['direction_cos']<-.5 and any(s['direction_cos']>=-.5 for s in band))
    win=min(band,key=lambda s:(-s['combined_score'],s['fixed_first_cost'],s['first']))
    out.append(dict(id=row['id'],decision=row['decision'],actual=row['angle'],band=len(band),
        tangent=int(used),predicted=math.degrees(math.acos(chosen['direction_cos'])) if used else None,
        removed=sum(s['reverse_excluded'] for s in band),changed=int(win['reverse_excluded'] and win['combined_score']>chosen['combined_score']+1e-5),
        k=d['solved_horizon'],down=int(d['horizon_shortened_by_infeasibility'])))
assert out
save('guard',out)
print(len(out),sum(x['removed']>0 for x in out),sum(x['changed'] for x in out),sum(x['down'] for x in out))
