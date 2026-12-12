#!/usr/bin/env python3
"""Offline 79021 map-frame, TF-temporal, and geometry-source diagnosis.

This tool reads only archived occupancy/TF evidence and the frozen Bookstore
world. It never contacts ROS, Gazebo, Nav2, or Explorer.
"""
import argparse
import csv
import gzip
import hashlib
import json
import math
from pathlib import Path

import cv2
import numpy as np
from scipy import ndimage
from scipy.spatial import cKDTree

from scripts.e2.verify_bookstore_spawn_clearance import collision_boxes


def yaw(q):
    return math.atan2(2 * (q[3] * q[2]), 1 - 2 * q[2] * q[2])


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def load_grid(root):
    meta = json.loads((root / 'cleanup_final.json').read_text())
    with gzip.open(root / 'cleanup_final.int8.gz', 'rb') as stream:
        data = np.frombuffer(stream.read(), dtype=np.int8)
    return data.reshape(meta['height'], meta['width']), meta


def tf_report(root):
    data = json.loads((root / 'numeric_tf_samples.json').read_text())['samples']
    rows = []
    for name, sample in data.items():
        m = sample['map_to_odom']; b = sample['odom_to_base']
        map_stamp = sample['map_stamp_ns']
        rows.append({
            'sample': name,
            'map_to_odom_stamp_delta_s': (m['stamp_ns'] - map_stamp) / 1e9,
            'odom_to_base_stamp_delta_s': (b['stamp_ns'] - map_stamp) / 1e9,
            'map_to_odom_x_m': m['translation_xyz'][0],
            'map_to_odom_y_m': m['translation_xyz'][1],
            'map_to_odom_yaw_deg': math.degrees(yaw(m['rotation_xyzw'])),
            'map_stamp_ns': map_stamp,
        })
    start = next(row for row in rows if row['sample'] == 'exploration_start')
    for row in rows:
        row['map_to_odom_delta_from_start_m'] = math.hypot(
            row['map_to_odom_x_m'] - start['map_to_odom_x_m'],
            row['map_to_odom_y_m'] - start['map_to_odom_y_m'])
        row['map_to_odom_yaw_delta_from_start_deg'] = row['map_to_odom_yaw_deg'] - start['map_to_odom_yaw_deg']
    max_pair_delta = max(max(abs(r['map_to_odom_stamp_delta_s']), abs(r['odom_to_base_stamp_delta_s'])) for r in rows)
    return {
        'schema': 'tag_ch2_79021_tf_temporal_consistency_v1',
        'samples': rows,
        'max_abs_tf_map_stamp_delta_s': max_pair_delta,
        'start_event_to_map_stamp_delta_s': 0.15,
        'start_transform_status': 'START_TRANSFORM_TEMPORAL_CONSISTENCY_UNVERIFIED',
        'reason': 'The pair is temporally close, but map_to_odom changes after start and no world_to_map is published.',
    }


def raster_geometry(world, reference):
    origin = reference['origin_world_xy_m']; res = reference['resolution_m']
    shape = (reference['height'], reference['width'])
    masks = {k: np.zeros(shape, np.uint8) for k in ('RELIABLE_WALL_STRUCTURE', 'RELIABLE_BUILDING_BOUNDARY', 'COMPLEX_MESH_PROXY')}
    boxes = collision_boxes(Path(world))

    def raster(vertices, out):
        pts = np.rint([[(x - origin[0]) / res, (y - origin[1]) / res] for x, y in vertices]).astype(np.int32)
        cv2.fillConvexPoly(out, cv2.convexHull(pts), 1)

    for name, pose, bounds, triangles in boxes:
        if triangles is not None:
            for tri in triangles:
                if max(v[2] for v in tri) >= .08 and min(v[2] for v in tri) <= .55:
                    raster([(v[0], v[1]) for v in tri], masks['RELIABLE_WALL_STRUCTURE'])
            continue
        if pose[2] + bounds[2][1] < .08 or pose[2] + bounds[2][0] > .55:
            continue
        category = 'RELIABLE_BUILDING_BOUNDARY' if name in {'ShopWindow_01_001', 'DoorB_01_001'} else 'COMPLEX_MESH_PROXY'
        c, s = math.cos(pose[5]), math.sin(pose[5])
        raster([(pose[0] + c*x - s*y, pose[1] + s*x + c*y) for x in bounds[0] for y in bounds[1]], masks[category])
    return masks


def geometry_rows(world, reference_path, map_grid, map_meta, transform):
    reference = json.loads(Path(reference_path).read_text())
    masks = raster_geometry(world, reference)
    occupied_y, occupied_x = np.nonzero(map_grid >= 50)
    occupied_points = np.column_stack((map_meta['origin_position_xyz'][0] + (occupied_x + .5) * map_meta['resolution_m'],
                                       map_meta['origin_position_xyz'][1] + (occupied_y + .5) * map_meta['resolution_m']))
    tree = cKDTree(occupied_points) if len(occupied_points) else None
    theta, tx, ty = transform
    c, s = math.cos(theta), math.sin(theta)
    rows = []
    for category, source in masks.items():
        boundary = source.astype(bool) & ndimage.binary_dilation(source.astype(bool))
        iy, ix = np.nonzero(boundary)
        world_points = np.column_stack((reference['origin_world_xy_m'][0] + (ix + .5) * reference['resolution_m'],
                                        reference['origin_world_xy_m'][1] + (iy + .5) * reference['resolution_m']))
        mapped = np.column_stack((c * world_points[:, 0] - s * world_points[:, 1] + tx,
                                  s * world_points[:, 0] + c * world_points[:, 1] + ty))
        gx = np.floor((mapped[:, 0] - map_meta['origin_position_xyz'][0]) / map_meta['resolution_m']).astype(int)
        gy = np.floor((mapped[:, 1] - map_meta['origin_position_xyz'][1]) / map_meta['resolution_m']).astype(int)
        inside = (gx >= 0) & (gy >= 0) & (gx < map_grid.shape[1]) & (gy < map_grid.shape[0])
        occupied = inside & (map_grid[np.clip(gy, 0, map_grid.shape[0]-1), np.clip(gx, 0, map_grid.shape[1]-1)] >= 50)
        residual = np.full(len(mapped), np.nan)
        if tree is not None and np.any(inside):
            residual[inside] = tree.query(mapped[inside])[0]
        finite = np.isfinite(residual)
        rows.append({
            'geometry_category': category,
            'sample_count': int(len(mapped)),
            'known_occupied_at_registered_cell': int(occupied.sum()),
            'known_free_at_registered_cell': int((inside & ~occupied).sum()),
            'outside_map': int((~inside).sum()),
            'residual_sample_count': int(finite.sum()),
            'residual_p50_m': float(np.percentile(residual[finite], 50)) if np.any(finite) else None,
            'residual_p95_m': float(np.percentile(residual[finite], 95)) if np.any(finite) else None,
            'residual_max_m': float(np.max(residual[finite])) if np.any(finite) else None,
            'source_geometry_status': 'SOURCE_BOUNDARY_CLASSIFIED',
        })
    return rows


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--evidence-root', type=Path, required=True)
    parser.add_argument('--world', type=Path, required=True)
    parser.add_argument('--reference', type=Path, required=True)
    parser.add_argument('--tf-json', type=Path, required=True)
    parser.add_argument('--geometry-csv', type=Path, required=True)
    args = parser.parse_args()
    root = args.evidence_root / 'episode/metrics/full_map_artifacts'
    grid, meta = load_grid(root)
    # Frozen historical world->final-map registration from 78002/79021 report.
    transform = (2.6537177564909853, -1.787820700531184, 7.208394304642179)
    temporal = tf_report(root)
    temporal['final_map_data_sha256'] = sha(root / 'cleanup_final.int8.gz')
    temporal['historical_registration'] = {'yaw_rad': transform[0], 'translation_xy_m': list(transform[1:]),
                                          'source': 'TAG_CH2_CHAPTER2_CALIBRATION_BOOKSTORE_RESULT.json'}
    args.tf_json.write_text(json.dumps(temporal, indent=2, sort_keys=True) + '\n')
    rows = geometry_rows(args.world, args.reference, grid, meta, transform)
    with args.geometry_csv.open('w', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
        writer.writeheader(); writer.writerows(rows)
    print(json.dumps({'tf_json': str(args.tf_json), 'geometry_csv': str(args.geometry_csv), 'geometry_rows': len(rows)}, sort_keys=True))


if __name__ == '__main__':
    main()
