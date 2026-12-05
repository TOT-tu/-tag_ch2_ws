#!/usr/bin/env python3
"""Production Observer process exercised through isolated Jazzy DDS."""
import json, os, signal, subprocess, tempfile, time, unittest
from pathlib import Path

class ProductionRosTransportTest(unittest.TestCase):
    def test_production_process_status_goal_cache_stall_and_close(self):
        root=Path(__file__).parents[2]; out=Path(tempfile.mkdtemp())/"observer"; out.mkdir(); cfg=json.loads((root/"scripts/e2/nav_stall_observer_config_v1.json").read_text()); cfg["topics"].update({"upstream_velocity":"/synthetic/upstream","collision_monitor_input":"/synthetic/input","collision_monitor_output":"/synthetic/output"}); cfg_path=out/"config.json"; cfg_path.write_text(json.dumps(cfg)); env=os.environ.copy(); env["ROS_DOMAIN_ID"]="231"; env["PYTHONPATH"]=str(root)+os.pathsep+env.get("PYTHONPATH","")
        proc=subprocess.Popen(["python3",str(root/"scripts/e2/nav_stall_observer.py"),"--output",str(out),"--run-id","jazzy-production","--episode-id","jazzy-episode","--config",str(cfg_path),"--source-revision","synthetic"],env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        try:
            self.assertEqual(rclpy_publish(),0); ready=json.loads((out/"observer_ready.json").read_text()); self.assertTrue(ready["ready"], ready); self.assertTrue(ready["clock_ready"], ready); self.assertTrue(ready["odometry_ready"], ready)
        finally:
            proc.send_signal(signal.SIGTERM); proc.wait(timeout=10)
        self.assertEqual(proc.returncode,0); shutdown=json.loads((out/"observer_shutdown.json").read_text()); self.assertTrue(shutdown["shutdown_observed"]); self.assertTrue(shutdown["flush_complete"]); counts=json.loads((out/"observer_status.json").read_text())["record_counts"]
        self.assertGreater(counts.get("odom_pose.jsonl",0),0); self.assertGreater(counts.get("navigate_status.jsonl",0),0); self.assertEqual(counts.get("costmap_snapshots/snapshot.jsonl",0),2); stall=[json.loads(x) for x in (out/"stall_proxy_events.jsonl").read_text().splitlines()]; self.assertGreaterEqual(len(stall),1); self.assertEqual(stall[0]["goal_uuid"],"01010101010101010101010101010101")

def rclpy_publish():
    import rclpy
    from rclpy.node import Node
    from rosgraph_msgs.msg import Clock
    from nav_msgs.msg import Odometry, OccupancyGrid
    from geometry_msgs.msg import Twist, TwistStamped
    from action_msgs.msg import GoalStatusArray, GoalStatus
    rclpy.init(args=None); n=Node("synthetic_observer_publisher"); pc=n.create_publisher(Clock,"/clock",10); po=n.create_publisher(Odometry,"/odom",10); pv=n.create_publisher(Twist,"/synthetic/upstream",10); pi=n.create_publisher(Twist,"/synthetic/input",10); ps=n.create_publisher(TwistStamped,"/synthetic/output",10); pm=n.create_publisher(OccupancyGrid,"/local_costmap/costmap",10); pst=n.create_publisher(GoalStatusArray,"/navigate_to_pose/_action/status",10)
    def publish(i,active=False,terminal=False):
        t=i*100_000_000; sec,nsec=divmod(t,1_000_000_000); c=Clock(); c.clock.sec=sec; c.clock.nanosec=nsec; pc.publish(c); o=Odometry(); o.header.frame_id="odom"; o.header.stamp.sec=sec; o.header.stamp.nanosec=nsec; o.pose.pose.orientation.w=1.; po.publish(o); m=OccupancyGrid(); m.header.frame_id="map"; m.header.stamp.sec=sec; m.header.stamp.nanosec=nsec; m.info.width=2; m.info.height=2; m.info.resolution=.05; m.data=[0,0,0,0]; pm.publish(m); v=Twist(); v.linear.x=.2; pv.publish(v); pi.publish(v); vs=TwistStamped(); vs.header.stamp.sec=sec; vs.header.stamp.nanosec=nsec; vs.twist.linear.x=.1; ps.publish(vs)
        if active or terminal:
            s=GoalStatusArray(); g=GoalStatus(); g.status=6 if terminal else 2; g.goal_info.goal_id.uuid=[1]*16; s.status_list=[g]; pst.publish(s)
        rclpy.spin_once(n,timeout_sec=.01); time.sleep(.005)
    for i in range(5): publish(i)
    for i in range(5,225): publish(i,active=True)
    publish(225,terminal=True); n.destroy_node(); rclpy.shutdown(); return 0

if __name__=="__main__": unittest.main()
