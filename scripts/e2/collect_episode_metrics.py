#!/usr/bin/env python3
"""ROS-side pilot sampler; missing measurements remain explicit and never PASS."""
import argparse, csv, json, math, signal, time
from pathlib import Path
from experiment_metrics import episode_interval_metrics
try:
    from rclpy.node import Node
    from nav_msgs.msg import OccupancyGrid, Odometry
    from rosgraph_msgs.msg import Clock
    from std_msgs.msg import String
    import rclpy
    from rclpy.qos import QoSProfile, ReliabilityPolicy, DurabilityPolicy
except ImportError:
    Node = None

from dataclasses import dataclass


@dataclass
class OdomSample:
    stamp_ns: int
    distance_m: float
    frame_id: str


class EpisodeMetricAccumulator:
    """Production event/odometry association with bounded interpolation."""
    def __init__(self, episode_id: str, max_odom_bracket_gap_s: float = 0.50,
                 max_single_side_delta_s: float = 0.25):
        self.episode_id = episode_id
        self.max_gap_ns = int(max_odom_bracket_gap_s * 1e9)
        self.max_side_ns = int(max_single_side_delta_s * 1e9)
        self.events = []
        self.samples = []
        self.distance = 0.0
        self._last_pose = None
        self._last_stamp = None
        self._frame_id = None
        self.rejections = []

    def add_odom(self, stamp_ns: int, x: float, y: float, frame_id: str):
        if stamp_ns <= 0 or not math.isfinite(float(stamp_ns)) or not math.isfinite(x) or not math.isfinite(y):
            self.rejections.append({"kind": "ODOMETRY", "reason": "INVALID_TIMESTAMP_OR_POSE"})
            return False
        if self._last_stamp is not None and stamp_ns < self._last_stamp:
            self.rejections.append({"kind": "ODOMETRY", "reason": "TIME_BACKWARDS", "stamp_ns": stamp_ns})
            return False
        if self._frame_id is not None and frame_id != self._frame_id:
            self.rejections.append({"kind": "ODOMETRY", "reason": "FRAME_CHANGED", "frame_id": frame_id})
            self._last_pose = None
        if self._last_pose is not None:
            self.distance += math.hypot(x - self._last_pose[0], y - self._last_pose[1])
        self._frame_id = frame_id
        self._last_pose = (x, y)
        self._last_stamp = stamp_ns
        self.samples.append(OdomSample(stamp_ns, self.distance, frame_id))
        return True

    def add_event_json(self, text: str):
        try:
            event = json.loads(text)
        except (TypeError, ValueError):
            self.rejections.append({"kind": "EVENT", "reason": "INVALID_JSON"})
            return False
        required = ("schema", "episode_id", "event_seq", "event", "clock_domain", "sim_time_ns")
        if any(key not in event for key in required) or event["schema"] != "tag_ch2_episode_boundary_event_v1":
            self.rejections.append({"kind": "EVENT", "reason": "SCHEMA_INVALID"})
            return False
        if event["episode_id"] != self.episode_id or event["clock_domain"] != "ROS_SIM_TIME" or int(event["sim_time_ns"]) <= 0:
            self.rejections.append({"kind": "EVENT", "reason": "IDENTITY_OR_TIME_INVALID", "event": event.get("event")})
            return False
        if any(old["event_seq"] == event["event_seq"] for old in self.events):
            self.rejections.append({"kind": "EVENT", "reason": "DUPLICATE_EVENT_SEQ", "event_seq": event["event_seq"]})
            return False
        self.events.append(event)
        self.events.sort(key=lambda value: (int(value["sim_time_ns"]), int(value["event_seq"])))
        return True

    def associate(self):
        associations = []
        for event in self.events:
            stamp = int(event["sim_time_ns"])
            left = next((sample for sample in reversed(self.samples) if sample.stamp_ns <= stamp), None)
            right = next((sample for sample in self.samples if sample.stamp_ns >= stamp), None)
            record = {"event_id": f"{self.episode_id}:{event['event_seq']}",
                      "event": event["event"], "source_sim_time_ns": stamp,
                      "left_odom_stamp_ns": None, "right_odom_stamp_ns": None,
                      "left_cumulative_distance_m": None, "right_cumulative_distance_m": None,
                      "association_method": "BOUNDED_LINEAR_INTERPOLATION",
                      "associated_distance_m": None, "association_status": "NOT_MEASURED",
                      "rejection_reason": None}
            if left is None or right is None:
                record["rejection_reason"] = "ODOMETRY_BRACKET_MISSING"
            elif right.stamp_ns - left.stamp_ns > self.max_gap_ns or stamp - left.stamp_ns > self.max_side_ns or right.stamp_ns - stamp > self.max_side_ns:
                record["rejection_reason"] = "ODOMETRY_BRACKET_OUTSIDE_BOUNDS"
            elif left.frame_id != right.frame_id:
                record["rejection_reason"] = "ODOMETRY_FRAME_MISMATCH"
            else:
                ratio = 0.0 if right.stamp_ns == left.stamp_ns else (stamp - left.stamp_ns) / (right.stamp_ns - left.stamp_ns)
                record.update(left_odom_stamp_ns=left.stamp_ns, right_odom_stamp_ns=right.stamp_ns,
                              left_cumulative_distance_m=left.distance_m, right_cumulative_distance_m=right.distance_m,
                              associated_distance_m=left.distance_m + ratio * (right.distance_m - left.distance_m),
                              interpolation_ratio=ratio, association_status="PASS")
            associations.append(record)
        return associations

    def interval_metrics(self):
        associations = self.associate()
        by_event = {record["event"]: record for record in associations if record["association_status"] == "PASS"}
        names = ("EXPLORATION_STARTED", "FRONTIER_EXHAUSTED", "RETURN_SUCCEEDED")
        missing = [name for name in names if name not in by_event]
        events = {"episode_id_start": self.episode_id, "episode_id_end": self.episode_id,
                  "time_domain": "sim"}
        if not missing:
            events.update(start_sim_time=by_event[names[0]]["source_sim_time_ns"] / 1e9,
                          frontier_end_sim_time=by_event[names[1]]["source_sim_time_ns"] / 1e9,
                          return_success_sim_time=by_event[names[2]]["source_sim_time_ns"] / 1e9,
                          start_distance_m=by_event[names[0]]["associated_distance_m"],
                          frontier_end_distance_m=by_event[names[1]]["associated_distance_m"],
                          return_success_distance_m=by_event[names[2]]["associated_distance_m"])
        result = episode_interval_metrics(events, [])
        result.update({"episode_id": self.episode_id, "time_domain": "sim",
                       "distance_source": "odometry_accumulated_distance_m",
                       "source_event_ids": [record["event_id"] for record in associations],
                       "measurement_status": "PASS" if not missing and not result["missing_reasons"] else "NOT_MEASURED",
                       "missing_reasons": result["missing_reasons"] + missing,
                       "associations": associations, "rejections": self.rejections})
        return result

def collector_status(sample_count, shutdown_observed, close_reason):
    return 'PASS' if sample_count > 0 and shutdown_observed else 'NOT_MEASURED'

class Collector(Node or object):
    def __init__(self, out, period, episode_id, max_odom_bracket_gap_s, max_single_side_delta_s):
        super().__init__('tag_ch2_e2_metrics_collector')
        self.out = Path(out); self.period = period; self.clock = None; self.pose = None
        self.map = None; self.last_sim = None; self.last_wall = time.monotonic()
        self.rows = []; self.distance = 0.0; self.close_reason = 'RUNNING'; self.shutdown_observed = False
        self.boundaries = EpisodeMetricAccumulator(episode_id, max_odom_bracket_gap_s, max_single_side_delta_s)
        self.timer = self.create_timer(.05, self.sample)
        self.create_subscription(Clock, '/clock', self.on_clock, 10)
        self.create_subscription(OccupancyGrid, '/map', self.on_map, 10)
        self.create_subscription(Odometry, '/odom', self.on_odom, 10)
        self.create_subscription(String, '/explore/episode_boundary_event', self.on_boundary_event,
                                 QoSProfile(depth=32, reliability=ReliabilityPolicy.RELIABLE,
                                            durability=DurabilityPolicy.TRANSIENT_LOCAL))
    def on_clock(self, msg): self.clock = msg.clock.sec + msg.clock.nanosec / 1e9
    def on_map(self, msg): self.map = msg
    def on_odom(self, msg):
        p = msg.pose.pose.position; cur = (float(p.x), float(p.y))
        if self.pose is not None: self.distance += math.hypot(cur[0] - self.pose[0], cur[1] - self.pose[1])
        self.pose = cur
        stamp_ns = int(msg.header.stamp.sec) * 1_000_000_000 + int(msg.header.stamp.nanosec)
        self.boundaries.add_odom(stamp_ns, cur[0], cur[1], msg.header.frame_id)

    def on_boundary_event(self, msg):
        self.boundaries.add_event_json(msg.data)
    def sample(self):
        if self.clock is None or (self.last_sim is not None and self.clock - self.last_sim < self.period): return
        self.last_sim = self.clock
        self.rows.append({'sim_time_s': self.clock, 'wall_time_s': time.monotonic() - self.last_wall,
                          'distance_m': self.distance, 'map_received': self.map is not None,
                          'pose_received': self.pose is not None, 'coverage_percent': 'NOT_MEASURED'})
    def request_shutdown(self, reason):
        self.close_reason = reason; self.shutdown_observed = True
        if rclpy.ok(): rclpy.shutdown()
    def close(self):
        self.out.mkdir(parents=True, exist_ok=True)
        fields = ['sim_time_s','wall_time_s','distance_m','map_received','pose_received','coverage_percent']
        with (self.out / 'episode_timeseries.csv').open('w', newline='') as h:
            w = csv.DictWriter(h, fieldnames=fields); w.writeheader(); w.writerows(self.rows)
        geometry = None
        if self.map is not None:
            i = self.map.info; geometry = {'frame_id': self.map.header.frame_id, 'resolution_m': i.resolution,
                'width': i.width, 'height': i.height, 'origin_x': i.origin.position.x, 'origin_y': i.origin.position.y,
                'known_cell_count': sum(1 for v in self.map.data if v >= 0)}
        status = collector_status(len(self.rows), self.shutdown_observed, self.close_reason)
        payload = {'schema':'tag_ch2_e2_metrics_collector_v2','status':status,'close_reason':self.close_reason,
                   'shutdown_observed':self.shutdown_observed,'coverage_reference':'NOT_VERIFIED',
                   'samples':len(self.rows),'distance_m':self.distance,'map_geometry':geometry,
                   'missing_values':'NOT_MEASURED'}
        (self.out / 'collector_status.json').write_text(json.dumps(payload, indent=2, sort_keys=True) + '\n')
        (self.out / 'episode_boundary_events.jsonl').write_text(
            ''.join(json.dumps(event, sort_keys=True) + '\n' for event in self.boundaries.events))
        (self.out / 'episode_boundary_associations.json').write_text(
            json.dumps(self.boundaries.associate(), indent=2, sort_keys=True) + '\n')
        (self.out / 'episode_interval_metrics.json').write_text(
            json.dumps(self.boundaries.interval_metrics(), indent=2, sort_keys=True) + '\n')

def main():
    p = argparse.ArgumentParser(); p.add_argument('--output', required=True); p.add_argument('--period-s', type=float, default=1.0)
    p.add_argument('--episode-id', required=True); p.add_argument('--max-odom-bracket-gap-s', type=float, default=0.50)
    p.add_argument('--max-single-side-delta-s', type=float, default=0.25); a = p.parse_args()
    if Node is None: raise SystemExit('RCLPY_UNAVAILABLE')
    rclpy.init(); n = Collector(a.output, a.period_s, a.episode_id, a.max_odom_bracket_gap_s, a.max_single_side_delta_s)
    def handle(signum, _frame): n.request_shutdown(signal.Signals(signum).name)
    signal.signal(signal.SIGINT, handle); signal.signal(signal.SIGTERM, handle)
    try: rclpy.spin(n)
    except KeyboardInterrupt: n.request_shutdown('KEYBOARD_INTERRUPT')
    finally:
        if n.close_reason == 'RUNNING': n.close_reason = 'SPIN_EXIT'
        n.close(); n.destroy_node()
        if rclpy.ok(): rclpy.shutdown()
if __name__ == '__main__': main()
