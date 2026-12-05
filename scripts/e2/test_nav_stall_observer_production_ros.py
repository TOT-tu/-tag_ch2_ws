#!/usr/bin/env python3
"""Runs the production observer entry point against isolated real ROS messages."""
import json, os, signal, subprocess, tempfile, time, unittest
from pathlib import Path

class ProductionRosTransportTest(unittest.TestCase):
    def test_production_process_receives_and_closes(self):
        root=Path(__file__).parents[2]; out=Path(tempfile.mkdtemp())/"observer"; out.mkdir()
        cfg=json.loads((root/"scripts/e2/nav_stall_observer_config_v1.json").read_text()); cfg["topics"].update({"upstream_velocity":"/synthetic/upstream","collision_monitor_input":"/synthetic/input","collision_monitor_output":"/synthetic/output"}); cfg_path=out/"config.json"; cfg_path.write_text(json.dumps(cfg))
        env=os.environ.copy(); env["ROS_DOMAIN_ID"]="231"; env["PYTHONPATH"]=str(root)+os.pathsep+env.get("PYTHONPATH","")
        cmd=["python3",str(root/"scripts/e2/nav_stall_observer.py"),"--output",str(out),"--run-id","jazzy-production","--episode-id","jazzy-episode","--config",str(cfg_path),"--source-revision","synthetic"]
        proc=subprocess.Popen(cmd,env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        try:
            code=rclpy_publish(env)
            self.assertEqual(code,0)
            ready=json.loads((out/"observer_ready.json").read_text()); self.assertTrue(ready["subscriptions_created"]); self.assertTrue(ready["clock_ready"]); self.assertTrue(ready["odometry_ready"]); self.assertTrue(ready["ready"])
        finally:
            proc.send_signal(signal.SIGTERM)
            proc.wait(timeout=10)
        self.assertEqual(proc.returncode,0,proc.stderr.read() if proc.stderr else "")
        shutdown=json.loads((out/"observer_shutdown.json").read_text()); self.assertTrue(shutdown["shutdown_observed"]); self.assertTrue(shutdown["flush_complete"])
        counts=json.loads((out/"observer_status.json").read_text())["record_counts"]
        self.assertGreater(counts.get("odom_pose.jsonl",0),0); self.assertGreater(counts.get("velocity_upstream.jsonl",0),0); self.assertGreater(counts.get("navigate_status.jsonl",0),0); self.assertGreater(counts.get("costmap_snapshots/snapshot.jsonl",0),0)

def rclpy_publish(env):
    import rclpy
    from rclpy.node import Node
    from rosgraph_msgs.msg import Clock
    from nav_msgs.msg import Odometry, OccupancyGrid
    from geometry_msgs.msg import Twist, TwistStamped
    from action_msgs.msg import GoalStatusArray, GoalStatus
    rclpy.init(args=None); n=Node("synthetic_observer_publisher")
    pc=n.create_publisher(Clock,"/clock",10); po=n.create_publisher(Odometry,"/odom",10); pv=n.create_publisher(Twist,"/synthetic/upstream",10); pi=n.create_publisher(Twist,"/synthetic/input",10); ps=n.create_publisher(TwistStamped,"/synthetic/output",10); pm=n.create_publisher(OccupancyGrid,"/local_costmap/costmap",10); pst=n.create_publisher(GoalStatusArray,"/navigate_to_pose/_action/status",10)
    for i in range(40):
        t=i*100_000_000; c=Clock(); c.clock.sec=0; c.clock.nanosec=t; pc.publish(c); o=Odometry(); o.header.frame_id="odom"; o.header.stamp.nanosec=t; o.pose.pose.orientation.w=1.; o.pose.pose.position.x=.01*i; po.publish(o); v=Twist(); v.linear.x=.2; pv.publish(v); pi.publish(v); vs=TwistStamped(); vs.header.stamp.nanosec=t; vs.twist.linear.x=.1; ps.publish(vs); m=OccupancyGrid(); m.header.frame_id="map"; m.header.stamp.nanosec=t; m.info.width=2; m.info.height=2; m.info.resolution=.05; m.data=[0,0,0,0]; pm.publish(m); s=GoalStatusArray(); g=GoalStatus(); g.status=2; g.goal_info.goal_id.uuid=[1]*16; s.status_list=[g]; pst.publish(s); rclpy.spin_once(n,timeout_sec=.05); time.sleep(.02)
    n.destroy_node(); rclpy.shutdown(); return 0

if __name__=="__main__": unittest.main()
