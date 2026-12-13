"""Derive runtime qualifications and conservative four-neighbour connectivity."""
from collections import deque
import argparse
import copy
import json
import math
from pathlib import Path
from multi_start_library import collision_boxes, clearance, ROBOT_RADIUS_M
from s1_data_admission_v2 import write


def build(source, output):
    library=json.loads(source.read_text()); library['schema']='tag_ch2_experiment_start_poses_v2'
    for scene,start in [('bookstore','BOOKSTORE_S1'),('corridor','CORRIDOR_S1')]:
        row=next(r for r in library['scenes'][scene]['candidates'] if r['start_id']==start)
        row['runtime_readiness_status']='PASS'
        row['explorer_dispatch_status']='PASS' if scene=='corridor' else 'NOT_RUN'
        row['full_exploration_status']='INCOMPLETE' if scene=='corridor' else 'NOT_RUN'
        row['validation_evidence']={'historical_run_id':93007 if scene=='corridor' else 93006,
            'root':'/home/robot/TAG_CH2_MULTI_START_AND_FULL_CAPTURE_RECOVERY_20261213'}
        if scene=='corridor':
            row.update(frontier_exhaustion='OBSERVED',return_to_start='NOT_COMPLETED')
        row['historical_validation_v1']=copy.deepcopy(row['validation_evidence'])
    scene=library['scenes']['bookstore']; boxes=collision_boxes(Path(scene['world']))
    step=.2; lower=-9.; upper=9.; n=round((upper-lower)/step)+1
    free=set()
    # A cell is free only if its entire square clears inflated collision geometry.
    for i in range(n):
        for j in range(n):
            x,y=lower+i*step,lower+j*step
            if clearance(x,y,boxes)[0][0] >= ROBOT_RADIUS_M+step/math.sqrt(2): free.add((i,j))
    components={}; count=0
    for cell in sorted(free):
        if cell in components: continue
        count+=1; q=deque([cell]);components[cell]=count
        while q:
            i,j=q.popleft()
            for neighbour in ((i-1,j),(i+1,j),(i,j-1),(i,j+1)):
                if neighbour in free and neighbour not in components:
                    components[neighbour]=count;q.append(neighbour)
    rows=[]
    for p in scene['candidates']:
        cell=(round((p['x']-lower)/step),round((p['y']-lower)/step))
        component=components.get(cell)
        p['free_space_component_id']=component
        # Verify the continuous short connector from actual pose to grid centre.
        connected=component is not None and all(clearance(p['x']+(lower+cell[0]*step-p['x'])*k/10,
                           p['y']+(lower+cell[1]*step-p['y'])*k/10,boxes)[0][0]>=ROBOT_RADIUS_M for k in range(11))
        p['connectivity_status']='PASS' if connected else 'CONNECTIVITY_NOT_VERIFIED'
        rows.append(dict(start_id=p['start_id'],component_id=component,status=p['connectivity_status']))
    write(output/'TAG_CH2_EXPERIMENT_START_POSES_V2.json',library)
    write(output/'TAG_CH2_BOOKSTORE_CONNECTIVITY_V2.json',dict(method='conservative_cell_inflation_four_neighbour_BFS',
        grid_step_m=step,world_sha256=scene['world_sha256'],safe_radius_m=ROBOT_RADIUS_M,
        cell_half_diagonal_inflation=step/math.sqrt(2),bounds=[lower,upper],component_count=count,
        free_cell_count=len(free),checks=rows,unproven_not_equivalent_to_unreachable=True))


if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--source',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    a=p.parse_args();build(a.source,a.output)
