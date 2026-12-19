"""Compare translations along the original B1 reverse heading."""
import json
import math
import cv2
import numpy as np
from scripts.e2.scene_start_audit import (WORLD_ROOT, ROOT, NAV, FROZEN, check_start,
                                          generate_scene_rois, obstacles)
spec = FROZEN["bookstore"]
world = WORLD_ROOT/spec["world_file"]
starts = ROOT/spec["start_file"]
definition = ROOT/spec["roi_file"]
mask, _, _, detail = generate_scene_rois("bookstore", world, starts, definition, NAV)["S1"]
shapes = [(name, cv2.convexHull(poly.astype(np.float32))) for name, poly in obstacles("bookstore", world)]
for distance in (0, .1, .2, .25, .30, .35, .40, .45, .5):
    yaw = -2.653717756491
    pose = dict(world_x_m=-4.956198621824216-distance*math.cos(yaw),
                world_y_m=5.530404044356381-distance*math.sin(yaw),
                world_z_m=.11, world_yaw_rad=yaw)
    print(json.dumps(dict(reverse_m=distance, **check_start(
        pose, json.loads(definition.read_text()), shapes, mask, detail["origin_world_xy_m"]))))
