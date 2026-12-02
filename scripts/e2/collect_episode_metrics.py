#!/usr/bin/env python3
"""ROS-side pilot sampler; missing measurements remain explicit and never PASS."""
import argparse, csv, json, math, signal, time
from pathlib import Path
try:
    from rclpy.node import Node
    from nav_msgs.msg import OccupancyGrid, Odometry
    from rosgraph_msgs.msg import Clock
    import rclpy
except ImportError:
    Node = None

def collector_status(sample_count, shutdown_observed, close_reason):
    return 'PASS' if sample_count > 0 and shutdown_observed else 'NOT_MEASURED'

class Collector(Node or object):
    def __init__(self, out, period):
        super().__init__('tag_ch2_e2_metrics_collector')
        self.out = Path(out); self.period = period; self.clock = None; self.pose = None
        self.map = None; self.last_sim = None; self.last_wall = time.monotonic()
        self.rows = []; self.distance = 0.0; self.close_reason = 'RUNNING'; self.shutdown_observed = False
        self.timer = self.create_timer(.05, self.sample)
        self.create_subscription(Clock, '/clock', self.on_clock, 10)
        self.create_subscription(OccupancyGrid, '/map', self.on_map, 10)
        self.create_subscription(Odometry, '/odom', self.on_odom, 10)
    def on_clock(self, msg): self.clock = msg.clock.sec + msg.clock.nanosec / 1e9
    def on_map(self, msg): self.map = msg
    def on_odom(self, msg):
        p = msg.pose.pose.position; cur = (float(p.x), float(p.y))
        if self.pose is not None: self.distance += math.hypot(cur[0] - self.pose[0], cur[1] - self.pose[1])
        self.pose = cur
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

def main():
    p = argparse.ArgumentParser(); p.add_argument('--output', required=True); p.add_argument('--period-s', type=float, default=1.0); a = p.parse_args()
    if Node is None: raise SystemExit('RCLPY_UNAVAILABLE')
    rclpy.init(); n = Collector(a.output, a.period_s)
    def handle(signum, _frame): n.request_shutdown(signal.Signals(signum).name)
    signal.signal(signal.SIGINT, handle); signal.signal(signal.SIGTERM, handle)
    try: rclpy.spin(n)
    except KeyboardInterrupt: n.request_shutdown('KEYBOARD_INTERRUPT')
    finally:
        if n.close_reason == 'RUNNING': n.close_reason = 'SPIN_EXIT'
        n.close(); n.destroy_node()
        if rclpy.ok(): rclpy.shutdown()
if __name__ == '__main__': main()
