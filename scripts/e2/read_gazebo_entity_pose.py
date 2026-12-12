#!/usr/bin/env python3
"""Read actual Gazebo Harmonic Pose_V via transport before Explorer Start."""
import argparse
import json
import math
from pathlib import Path
import subprocess
import time


def parse_json_stream(raw):
    """Parse gz JSON output that may contain more than one JSON document."""
    decoder = json.JSONDecoder()
    offset = 0
    documents = []
    while offset < len(raw):
        while offset < len(raw) and raw[offset].isspace():
            offset += 1
        if offset >= len(raw):
            break
        document, end = decoder.raw_decode(raw, offset)
        documents.append(document)
        offset = end
    if not documents:
        raise json.JSONDecodeError('no JSON document', raw, 0)
    pose_documents = [item for item in documents if isinstance(item, dict) and 'pose' in item]
    return pose_documents[-1] if pose_documents else documents[-1]


def extract_pose(payload,name):
    poses=payload.get('pose',[])
    if isinstance(poses,dict):poses=[poses]
    matches=[p for p in poses if p.get('name')==name]
    if len(matches)!=1:raise ValueError('GAZEBO_ENTITY_IDENTITY_NOT_UNIQUE_OR_MISSING')
    pose=matches[0];p=pose.get('position',{});q=pose.get('orientation',{})
    xyz=[float(p.get(k,0.0)) for k in ('x','y','z')]
    quat=[float(q.get(k,1.0 if k=='w' else 0.0)) for k in ('x','y','z','w')]
    if not all(map(math.isfinite,xyz+quat)) or abs(sum(v*v for v in quat)-1)>.02:
        raise ValueError('GAZEBO_POSE_INVALID')
    yaw=math.atan2(2*(quat[3]*quat[2]+quat[0]*quat[1]),1-2*(quat[1]**2+quat[2]**2))
    stamp=payload.get('header',{}).get('stamp',{})
    if not isinstance(stamp,dict) or (int(stamp.get('sec',0))*1_000_000_000+int(stamp.get('nsec',0)))<=0:
        raise ValueError('GAZEBO_POSE_STAMP_INVALID')
    return {'entity_name':name,'frame':'world','position_xyz':xyz,'orientation_xyzw':quat,
            'yaw_rad':yaw,'gazebo_stamp':stamp}


def evaluate(payload,name,start):
    actual=extract_pose(payload,name)
    expected=[start[k] for k in ('world_x_m','world_y_m','world_z_m','world_yaw_rad')]
    actual['expected_world_pose']=expected
    actual['position_error_m']=math.dist(actual['position_xyz'],expected[:3])
    actual['yaw_error_rad']=abs(math.atan2(math.sin(actual['yaw_rad']-expected[3]),math.cos(actual['yaw_rad']-expected[3])))
    actual['status']='PASS' if actual['position_error_m']<=.15 and actual['yaw_error_rad']<=.20 else 'GAZEBO_START_POSE_MISMATCH'
    return actual


def read(world,name,start,output,metadata=None):
    topic=f'/world/{world}/pose/info'
    try:
        listing=subprocess.run(['gz','topic','-l'],capture_output=True,text=True,timeout=8,check=True)
        if topic not in listing.stdout.splitlines():raise ValueError('GAZEBO_POSE_TOPIC_MISSING')
        response=subprocess.run(['gz','topic','-e','-t',topic,'-n','1','--json-output'],
            capture_output=True,text=True,timeout=12,check=True)
        payload=parse_json_stream(response.stdout)
        result=evaluate(payload,name,start)
        result.update(schema='tag_ch2_gazebo_entity_pose_readback_v1',source_topic=topic,
                      source_type='gz.msgs.Pose_V',read_monotonic_ns=time.monotonic_ns())
    except (OSError,ValueError,subprocess.SubprocessError,json.JSONDecodeError) as error:
        result={'schema':'tag_ch2_gazebo_entity_pose_readback_v1','status':'GAZEBO_ENTITY_POSE_NOT_VERIFIED',
                'source_topic':topic,'entity_name':name,'error_type':type(error).__name__,'error':str(error),
                'read_monotonic_ns':time.monotonic_ns()}
    if metadata:
        result.update(metadata)
    Path(output).write_text(json.dumps(result,indent=2,sort_keys=True)+'\n')
    return result


def main():
    p=argparse.ArgumentParser();p.add_argument('--starts',type=Path,required=True)
    p.add_argument('--start',default='S1');p.add_argument('--world',default='default')
    p.add_argument('--entity',default='mogi_bot');p.add_argument('--output',type=Path,required=True)
    p.add_argument('--episode-id',default='NOT_VERIFIED');p.add_argument('--algorithm-sha',default='NOT_VERIFIED')
    p.add_argument('--scene-sha',default='NOT_VERIFIED')
    a=p.parse_args();starts=json.loads(a.starts.read_text())['starts']
    if a.start not in starts: raise SystemExit('GAZEBO_START_NAME_NOT_FOUND')
    start=starts[a.start]
    result=read(a.world,a.entity,start,a.output,{'start_name':a.start,'episode_id':a.episode_id,
        'algorithm_runtime_sha':a.algorithm_sha,'scene_sha256':a.scene_sha})
    print(json.dumps(result,sort_keys=True))
    if result['status']!='PASS':raise SystemExit(78)


if __name__=='__main__':main()
