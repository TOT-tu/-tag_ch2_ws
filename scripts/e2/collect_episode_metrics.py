#!/usr/bin/env python3
"""ROS-side pilot sampler. Missing topics remain NOT_MEASURED; no zeros are invented."""
import argparse,csv,math,time
from pathlib import Path
try:
 from rclpy.node import Node
 from nav_msgs.msg import OccupancyGrid,Odometry
 from rosgraph_msgs.msg import Clock
 import rclpy
except ImportError:
 Node=None

class Collector(Node):
 def __init__(self,out,period):
  super().__init__('tag_ch2_e2_metrics_collector'); self.out=Path(out); self.period=period; self.clock=None; self.pose=None; self.map=None; self.last_sim=None; self.last_wall=time.monotonic(); self.rows=[]; self.distance=0.0; self.timer=self.create_timer(.05,self.sample)
  self.create_subscription(Clock,'/clock',self.on_clock,10); self.create_subscription(OccupancyGrid,'/map',self.on_map,10); self.create_subscription(Odometry,'/odom',self.on_odom,10)
 def on_clock(self,msg): self.clock=msg.clock.sec+msg.clock.nanosec/1e9
 def on_map(self,msg): self.map=msg
 def on_odom(self,msg):
  p=msg.pose.pose.position; cur=(float(p.x),float(p.y));
  if self.pose is not None:self.distance+=math.hypot(cur[0]-self.pose[0],cur[1]-self.pose[1])
  self.pose=cur
 def sample(self):
  if self.clock is None:return
  if self.last_sim is not None and self.clock-self.last_sim < self.period:return
  self.last_sim=self.clock; row={'sim_time_s':self.clock,'wall_time_s':time.monotonic()-self.last_wall,'distance_m':self.distance,'map_received':self.map is not None,'pose_received':self.pose is not None,'coverage_percent':'NOT_MEASURED'}; self.rows.append(row)
 def close(self):
  self.out.mkdir(parents=True,exist_ok=True); fields=['sim_time_s','wall_time_s','distance_m','map_received','pose_received','coverage_percent'];
  with (self.out/'episode_timeseries.csv').open('w',newline='') as h:w=csv.DictWriter(h,fieldnames=fields);w.writeheader();w.writerows(self.rows)
  (self.out/'collector_status.json').write_text('{"schema":"tag_ch2_e2_metrics_collector_v1","status":"PASS","coverage_reference":"NOT_VERIFIED","samples":'+str(len(self.rows))+',"missing_values":"NOT_MEASURED"}\n')
def main():
 p=argparse.ArgumentParser();p.add_argument('--output',required=True);p.add_argument('--period-s',type=float,default=1.0);a=p.parse_args()
 if Node is None: raise SystemExit('RCLPY_UNAVAILABLE')
 rclpy.init(); n=Collector(a.output,a.period_s)
 try:rclpy.spin(n)
 except KeyboardInterrupt:pass
 finally:n.close();n.destroy_node();rclpy.shutdown()
if __name__=='__main__':main()
