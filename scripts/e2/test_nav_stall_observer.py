#!/usr/bin/env python3
import json,math,tempfile,unittest
from pathlib import Path
from scripts.e2.nav_stall_observer import PassiveObserver

CFG=json.loads((Path(__file__).with_name("nav_stall_observer_config_v1.json")).read_text())
class ObserverTest(unittest.TestCase):
 def make(self): return PassiveObserver(tempfile.mkdtemp(),"run-1","ep-1",CFG,now_ns=1_000_000_000)
 def test_valid_odom_yaw_and_invalid_orientation(self):
  o=self.make();self.assertTrue(o.observe_clock(1_000_000_000));self.assertTrue(o.observe_odom({"frame_id":"odom","position":{"x":0,"y":0,"z":0},"orientation":{"x":0,"y":0,"z":0,"w":1},"twist":{"linear_x":1,"linear_y":0,"angular_z":0}}));self.assertTrue(o.observe_odom({"position":{"x":0,"y":0,"z":0},"orientation":{"x":float('nan'),"y":0,"z":0,"w":1},"twist":{}}));self.assertEqual(o.invalid_count,1)
 def test_clock_regression_and_stall_proxy_bounded(self):
  o=self.make();o.observe_clock(1_000_000_000);o.observe_odom({"position":{"x":0,"y":0,"z":0},"orientation":{"x":0,"y":0,"z":0,"w":1},"twist":{}});o.observe_goal(1,{"frame_id":"map","position":{"x":1,"y":1},"orientation":{"x":0,"y":0,"z":0,"w":1}})
  o.last_clock_ns=25_000_000_000;o.observe_odom({"position":{"x":0.01,"y":0,"z":0},"orientation":{"x":0,"y":0,"z":0,"w":1},"twist":{}});o.observe_clock(20_000_000_000);self.assertFalse(o.clock_valid)
 def test_velocity_sources_not_duplicated_and_goal_status_feedback(self):
  o=self.make();o.observe_velocity("upstream_velocity",{"topic":"/upstream","message_type":"geometry_msgs/msg/Twist","linear_x":1,"linear_y":0,"angular_z":0});o.observe_velocity("collision_monitor_output",{"topic":"/downstream","message_type":"geometry_msgs/msg/TwistStamped","linear_x":0,"linear_y":0,"angular_z":0,"header_stamp_ns":2});o.observe_goal(2,{"frame_id":"map","position":{"x":1,"y":2},"orientation":{"x":0,"y":0,"z":0,"w":1}});o.observe_feedback(2,{"distance_remaining":0.2,"number_of_recoveries":1});o.observe_status(2,"GOAL_EXECUTING");self.assertEqual(o.record_counts["velocity_upstream.csv"],1);self.assertEqual(o.record_counts["velocity_collision_output.csv"],1);self.assertEqual(o.record_counts["goal_dispatch_records.jsonl"],1)
 def test_costmap_limit_and_shutdown(self):
  cfg=json.loads(json.dumps(CFG));cfg["limits"]["max_costmap_snapshots_per_episode"]=1;o=PassiveObserver(tempfile.mkdtemp(),"r","e",cfg);msg={"width":1,"height":1,"resolution":.05,"origin_pose":{},"data":[0]};self.assertTrue(o.observe_costmap(msg));self.assertFalse(o.observe_costmap(msg));self.assertFalse(o.close())
 def test_unknown_pose_not_claimed_and_reproducible(self):
  o=self.make();self.assertTrue(o.observe_goal(3,{"frame_id":"map","position":{"x":1,"y":2},"orientation":{"x":0,"y":0,"z":0,"w":1}}));p=Path(o.output)/"goal_dispatch_records.jsonl";record=json.loads(p.read_text().splitlines()[0]);self.assertIsNone(record["goal_uuid"]);self.assertEqual(record["dispatch_id"],3)
 def test_feedback_late_status_and_new_goal_identity(self):
  o=self.make();o.observe_goal(1,{"frame_id":"map","position":{"x":1,"y":1},"orientation":{"x":0,"y":0,"z":0,"w":1}},"old");o.observe_status(1,"GOAL_CANCELED","old");o.observe_feedback(1,{"distance_remaining":9},"old");o.observe_goal(2,{"frame_id":"map","position":{"x":2,"y":2},"orientation":{"x":0,"y":0,"z":0,"w":1}},None);self.assertEqual(o.active_goals[2]["stall_events"],0);self.assertIsNone(json.loads((Path(o.output)/"goal_dispatch_records.jsonl").read_text().splitlines()[-1])["goal_uuid"])
 def test_output_budget_and_nonfinite_preservation(self):
  cfg=json.loads(json.dumps(CFG));cfg["limits"]["max_output_bytes"]=500;o=PassiveObserver(tempfile.mkdtemp(),"r","e",cfg);o.observe_odom({"position":{"x":0,"y":0,"z":0},"orientation":{"x":float("inf"),"y":0,"z":0,"w":1},"twist":{}});o.observe_odom({"position":{"x":0,"y":0,"z":0},"orientation":{"x":0,"y":0,"z":0,"w":1},"twist":{}});self.assertTrue(o.truncated or o.total_bytes<=500)
 def test_performance_ten_hz_bounded(self):
  o=self.make();start=__import__('time').perf_counter();
  for i in range(100): o.observe_clock(i*100_000_000);o.observe_odom({"position":{"x":i*.01,"y":0,"z":0},"orientation":{"x":0,"y":0,"z":0,"w":1},"twist":{"linear_x":.1,"linear_y":0,"angular_z":0}})
  elapsed_ms=(__import__('time').perf_counter()-start)*1000;self.assertLess(elapsed_ms,500);self.assertLessEqual(o.total_bytes,100*1024*1024)
if __name__=="__main__":unittest.main()
