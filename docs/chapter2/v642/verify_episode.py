"""Verify V642-specific live properties. Export measured odometry, never a synthetic Nav2 plan."""
from compare import *
import sys,re,math
def verify(n):
    p=Path('runs')/str(n)
    e=p/'episode'
    c=read(p.with_suffix('.container_state.json'))[0]
    env=dict(x.split('=',1) for x in c['Config']['Env'])
    assert env['GZ_PARTITION']==c['Name'][1:] and env['ROS_DOMAIN_ID']==str(60+n%100)
    assert c['Name'].endswith('_'+str(n))
    req=read(e/'episode_request.json')
    assert req['algorithm_id']=='ORIGINAL_MRTSP' and req['engineering_pilot']
    assert ' -s -r ' in ' '.join(read(e/'gazebo_seed.json')['cmd'])
    delta=(read(e/'environment_readiness_stable.json')['phase_started_ns']-read(e/'environment_readiness.json')['checked_ns'])/1e9
    assert delta>=3
    r=read(e/'prestart_parameter_readback.json')
    assert list(r['parameter_results'])==['/frontier_explorer'] and r['parameter_spec_count']==44
    assert not list(e.rglob('raw_costmap_pairs/*'))
    od=[]
    for line in (e/'nav_diagnostic/odom_pose.jsonl').read_text().splitlines():
        x=json.loads(line)
        assert x['episode_id']==req['episode_id']
        if x['record_validity']=='VALID':
            v=x['payload']['position']
            od.append((x['receive_monotonic_ns'],v['x'],v['y']))
    log=(e/'frontier_explorer.log').read_text()
    starts=re.findall(r'CH2_TIMING phase=goal_response .*dispatch=(\d+) accepted=1 ns=(\d+)',log)
    ends=dict(re.findall(r'CH2_TIMING phase=terminal dispatch=(\d+) ns=(\d+)',log))
    assert starts and len(starts)==len(ends)==log.count('NavigateToPose goal accepted goal_uuid=')
    paths=[]
    for i,t in starts:
        samples=[]
        length=0
        for pt in od:
            if int(t)<=pt[0]<=int(ends[i]):
                if samples:length+=math.dist(samples[-1][1:],pt[1:])
                samples.append(pt)
                if length>=1:break
        paths.append(dict(dispatch=i,recorded_length_m=length,reached_metre=length>=1,odom_ns_xy=samples))
    assert any(x['reached_metre'] for x in paths)
    Path(str(n)+'.odom_prefix.json').write_text(json.dumps(paths)+'\n')
    print(n,'stable_gap',round(delta,3),'domain',env['ROS_DOMAIN_ID'],'odom',len(od),'goals',len(paths),'metre',sum(x['reached_metre'] for x in paths))
for n in sys.argv[1:]:verify(int(n))
