#!/usr/bin/env python3
"""Bounded, read-only Jazzy subscriptions; no control/action/service requests."""

import argparse
from collections import Counter
import hashlib
import json
import math
import time

import rclpy
from rclpy.node import Node
from rclpy.qos import DurabilityPolicy, QoSProfile, ReliabilityPolicy
from rclpy.time import Time
from rosidl_runtime_py.utilities import get_message
from tf2_ros import Buffer, TransformListener


def stamp(value):
    return {"sec": value.sec, "nanosec": value.nanosec}


def seconds(value):
    return value.sec + value.nanosec * 1e-9


def orientation(q):
    return {"x": q.x, "y": q.y, "z": q.z, "w": q.w}


def position(p):
    return {"x": p.x, "y": p.y, "z": p.z}


def yaw(q):
    return math.atan2(2 * (q.w * q.z + q.x * q.y),
                      1 - 2 * (q.y * q.y + q.z * q.z))


class Probe(Node):
    def __init__(self):
        super().__init__("tag_ch2_b1_map_probe")
        self.tf_buffer = Buffer()
        self.listener = TransformListener(self.tf_buffer, self)
        self.records = {}
        self.subscriptions_kept = []
        self.discovery = {}
        self.clock_samples = []
        self.odom_samples = []

    def discover(self):
        types = dict(self.get_topic_names_and_types())
        self.discovery = types
        names = ["/map", "/map_updates", "/global_costmap/costmap",
                 "/global_costmap/costmap_raw", "/global_costmap/costmap_raw_updates",
                 "/global_costmap/costmap_updates", "/explore/frontiers",
                 "/odom", "/clock"]
        for name in names:
            if name not in types:
                self.records[name] = {"status": "NOT_RUNTIME_VERIFIED", "reason": "not discovered"}
                continue
            type_name = types[name][0]
            endpoints = self.get_publishers_info_by_topic(name)
            transient = bool(endpoints) and all(
                endpoint.qos_profile.durability == DurabilityPolicy.TRANSIENT_LOCAL
                for endpoint in endpoints)
            # BEST_EFFORT request is compatible with both reliable and best-effort
            # publishers. Match durability to receive retained full maps where offered.
            qos = QoSProfile(depth=10, reliability=ReliabilityPolicy.BEST_EFFORT,
                             durability=DurabilityPolicy.TRANSIENT_LOCAL if transient
                             else DurabilityPolicy.VOLATILE)
            self.records[name] = {"type": type_name, "publisher_count": len(endpoints),
                                  "requested_durability": str(qos.durability), "samples": []}
            callback = lambda msg, name=name: self.receive(name, msg)
            self.subscriptions_kept.append(self.create_subscription(get_message(type_name),
                                                                   name, callback, qos))

    def receive(self, name, message):
        if name == "/clock":
            self.clock_samples.append({"wall_monotonic": time.monotonic(),
                                       "simulation_seconds": seconds(message.clock)})
            return
        if name == "/odom":
            self.odom_samples.append({"stamp": stamp(message.header.stamp),
                                      "position": position(message.pose.pose.position),
                                      "linear": position(message.twist.twist.linear),
                                      "angular": position(message.twist.twist.angular)})
            return
        record = self.records[name]
        sample = {"received_monotonic": time.monotonic()}
        if hasattr(message, "header"):
            sample.update(frame_id=message.header.frame_id, stamp=stamp(message.header.stamp))
        if hasattr(message, "markers"):
            sample["marker_count"] = len(message.markers)
            record["samples"].append(sample)
            return
        values = Counter(int(value) for value in message.data)
        sample.update(data_length=len(message.data), minimum=min(values) if values else None,
                      maximum=max(values) if values else None,
                      sha256=hashlib.sha256(memoryview(message.data).tobytes()).hexdigest())
        if record["type"] == "nav_msgs/msg/OccupancyGrid":
            metadata = message.info
            width, height = metadata.width, metadata.height
            sample.update(known=sum(n for v, n in values.items() if v >= 0),
                          unknown=values[-1], occupied_threshold_65=sum(
                              n for v, n in values.items() if v >= 65),
                          encoded_100=values[100],
                          invalid=sum(n for v, n in values.items() if v < -1 or v > 100))
            sample["map_load_time"] = stamp(metadata.map_load_time)
        elif record["type"] == "nav2_msgs/msg/Costmap":
            metadata = message.metadata
            width, height = metadata.size_x, metadata.size_y
            sample.update(count_0=values[0], count_253=values[253],
                          count_254=values[254], count_255=values[255],
                          other_valid=sum(n for v, n in values.items() if 1 <= v <= 252),
                          update_time=stamp(metadata.update_time),
                          map_load_time=stamp(metadata.map_load_time))
        else:
            width = getattr(message, "size_x", getattr(message, "width", 0))
            height = getattr(message, "size_y", getattr(message, "height", 0))
            sample.update(x=message.x, y=message.y, width=width, height=height,
                          length_matches=width * height == len(message.data))
            record["samples"].append(sample)
            return
        theta = yaw(metadata.origin.orientation)
        sample.update(width=width, height=height, resolution=metadata.resolution,
                      origin_position=position(metadata.origin.position),
                      origin_orientation=orientation(metadata.origin.orientation), yaw=theta,
                      length_matches=width * height == len(message.data))
        sample["corners_world"] = [
            [metadata.origin.position.x + math.cos(theta) * x - math.sin(theta) * y,
             metadata.origin.position.y + math.sin(theta) * x + math.cos(theta) * y]
            for x, y in [(0, 0), (width * metadata.resolution, 0),
                         (width * metadata.resolution, height * metadata.resolution),
                         (0, height * metadata.resolution)]]
        record["samples"].append(sample)

    def result(self, duration):
        for topic, record in self.records.items():
            samples = record.get("samples", [])
            if topic in ("/clock", "/odom"):
                auxiliary = self.clock_samples if topic == "/clock" else self.odom_samples
                record["status"] = "RUNTIME_VERIFIED" if auxiliary else "DISCOVERED_NOT_RECEIVED"
                record["received_count"] = len(auxiliary)
            if "status" not in record:
                record["status"] = "RUNTIME_VERIFIED" if samples else "DISCOVERED_NOT_RECEIVED"
                record["received_count"] = len(samples)
            if len(samples) > 1:
                interval = samples[-1]["received_monotonic"] - samples[0]["received_monotonic"]
                record["wall_hz_including_retained_first"] = (len(samples) - 1) / interval
                changes = 0
                same_geometry_changes = 0
                geometry_keys = ("width", "height", "resolution", "origin_position",
                                 "origin_orientation")
                for a, b in zip(samples, samples[1:]):
                    if a.get("sha256") != b.get("sha256"):
                        changes += 1
                        if all(a.get(key) == b.get(key) for key in geometry_keys):
                            same_geometry_changes += 1
                record["content_change_count"] = changes
                record["same_geometry_content_change_count"] = same_geometry_changes
        transforms = {}
        for base in ("base_link", "base_footprint"):
            try:
                transform = self.tf_buffer.lookup_transform("map", base, Time())
                transforms[base] = {"status": "RUNTIME_VERIFIED", "frame_id": transform.header.frame_id,
                                    "child_frame_id": transform.child_frame_id,
                                    "stamp": stamp(transform.header.stamp),
                                    "translation": position(transform.transform.translation),
                                    "rotation": orientation(transform.transform.rotation)}
            except Exception as error:
                transforms[base] = {"status": "NOT_RUNTIME_VERIFIED", "error": str(error)}
        odometry = {"count": len(self.odom_samples)}
        if self.odom_samples:
            first, last = self.odom_samples[0], self.odom_samples[-1]
            odometry.update(first=first, last=last, displacement_xyz=math.sqrt(sum(
                (first["position"][k] - last["position"][k]) ** 2 for k in ("x", "y", "z"))),
                max_abs_reported_velocity=max(abs(sample["linear"][k])
                    for sample in self.odom_samples for k in ("x", "y", "z")))
        return {"source": "live ROS2 Jazzy container; read-only probe", "duration_wall_s": duration,
                "domain_id": self.context.get_domain_id(), "topics": self.records,
                "tf": transforms, "odom": odometry,
                "clock": {"count": len(self.clock_samples),
                          "first": self.clock_samples[0] if self.clock_samples else None,
                          "last": self.clock_samples[-1] if self.clock_samples else None}}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--seconds", type=float, default=25.0)
    args = parser.parse_args()
    rclpy.init()
    node = Probe()
    # Bounded discovery without a ROS daemon dependency.
    start = time.monotonic()
    while time.monotonic() - start < 2:
        rclpy.spin_once(node, timeout_sec=0.1)
    node.discover()
    start = time.monotonic()
    while time.monotonic() - start < args.seconds:
        rclpy.spin_once(node, timeout_sec=0.1)
    result = node.result(time.monotonic() - start)
    node.destroy_node()
    rclpy.shutdown()
    print(json.dumps(result, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
