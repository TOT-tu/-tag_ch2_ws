"""Offline geometric diagnostics, no fitted transform and no admission decision."""
import cmath, gzip, hashlib, json, math
from pathlib import Path
import cv2
import numpy as np
from scipy.spatial import cKDTree
from scipy.ndimage import binary_dilation, binary_propagation
from scripts.e2.scene_start_audit import calibrate, generate_scene_rois, NAV, FROZEN, ROOT, WORLD_ROOT
if not __debug__:
    raise RuntimeError('assertions required')
def read(f):
    return json.loads(f.read_bytes())
def xy(v):
    return complex(*v[:2])
def rot(q):
    x,y,z,w=q
    return cmath.exp(1j*math.atan2(2*(w*z+x*y),1-2*(y*y+z*z)))
def pose(t):
    a,b=t['map_to_odom'],t['odom_to_base']
    return xy(a['translation_xyz'])+rot(a['rotation_xyzw'])*xy(b['translation_xyz']),rot(a['rotation_xyzw'])*rot(b['rotation_xyzw'])
def points(g,mask):
    return (np.argwhere(mask)[:,::-1]+.5)*g['resolution']+g['origin']
def samples(p,scene):
    m=p/'episode/metrics/full_map_artifacts'
    v=read(p/'episode/gazebo_initial_entity_pose.json')
    t=read(m/'numeric_tf_samples.json')
    name='cleanup_final' if '8701' in p.name else 'exploration_end'
    anchor=name if name=='cleanup_final' else 'exploration_start'
    meta=read(m/(name+'.json'))
    assert v['scene_id']==scene and v['status']=='PASS' and v['world_sha256']==FROZEN[scene]['world']
    assert t['run_id']==meta['run_id']==v['episode_id'] and t['samples'][anchor]['status']=='PASS'
    data=(m/(name+'.int8.gz')).read_bytes()
    assert hashlib.sha256(data).hexdigest()==meta['compressed_sha256']
    raw=gzip.decompress(data)
    assert hashlib.sha256(raw).hexdigest()==meta['data_sha256']
    grid=np.frombuffer(raw,dtype='int8').reshape(meta['height'],meta['width'])
    y,x=np.nonzero(grid>=65)
    a,r=pose(t['samples'][anchor])
    z=xy(meta['origin_position_xyz'])+((x+.5)+1j*(y+.5))*meta['resolution_m']*rot(meta['origin_orientation_xyzw'])
    world=(z-a)*rot(v['orientation_xyzw'])/r+xy(v['position_xyz'])
    return np.column_stack([world.real,world.imag])
for scene,prefix,paths in [
        ('bookstore','B',['../TAG_CH2_V633O_endpoint/runs/B2O_87068','runs/B1J_87071']),
        ('corridor','C',['../TAG_CH2_V633/runs/C0J_87022','runs/C1J_87072'])]:
    report,_=calibrate(scene)
    spec=FROZEN[scene]
    generated=generate_scene_rois(scene,WORLD_ROOT/spec['world_file'],ROOT/spec['start_file'],ROOT/spec['roi_file'],NAV)
    mask,occupied,*_=next(iter(generated.values()))
    interior=binary_propagation(mask,mask=occupied==0)
    surface=points(report,binary_dilation(interior)&occupied.astype(bool))
    assert len(surface)>0
    # Select world corners before looking at the SLAM data, at least 2 m apart.
    corners=cv2.goodFeaturesToTrack(interior.astype('uint8'),12,.04,40,blockSize=5)
    landmarks=(corners[:,0,:]+.5)*report['resolution']+report['origin']
    assert len(landmarks)>=4 and np.linalg.matrix_rank(landmarks-landmarks.mean(axis=0))==2
    print(scene,report['mask_sha256'],report['cells'],'world corners',landmarks.round(3).tolist())
    for p in [*sorted(Path('../TAG_CH2_V632/runs').glob(prefix+'?J_8701[4-9]')),*map(Path,paths)]:
        actual=samples(p,scene)
        a,b=cKDTree(surface),cKDTree(actual)
        residuals=[]
        for i,center in enumerate(landmarks):
            x=surface[a.query_ball_point(center,.4)]
            y=actual[b.query_ball_point(center,.4)]
            if min(len(x),len(y))<5:
                continue
            residuals.append([i,*[round(float(np.percentile(d,95)),3)
                                  for d in (b.query(x)[0],a.query(y)[0])]])
        print(p.name,'matched windows',len(residuals),'index/world-to-map p95/map-to-world p95 (m)',residuals)
