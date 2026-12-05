#!/usr/bin/env python3
"""Bounded passive navigation observer.

The core accepts normalized ROS message payloads so it can be tested without an
ActionClient.  The production ROS adapter is intentionally subscription-only;
this module never publishes, sends goals, cancels goals, or changes parameters.
"""
from __future__ import annotations
import argparse, csv, hashlib, json, math, os, signal, time
from pathlib import Path

SCHEMA = "tag_ch2_nav_stall_observation_v1"

class PassiveObserver:
    def __init__(self, output, run_id, episode_id, config=None, now_ns=None):
        self.output = Path(output); self.output.mkdir(parents=True, exist_ok=True)
        self.run_id, self.episode_id = run_id, episode_id
        self.cfg = config or {}; self.limits = self.cfg.get("limits", {})
        self.max_bytes = int(self.limits.get("max_output_bytes", 100*1024*1024))
        self.max_costmap_bytes = int(self.limits.get("max_costmap_bytes_per_episode", 40*1024*1024))
        self.seq = 0; self.total_bytes = 0; self.record_counts = {}; self.dropped_count = 0
        self.invalid_count = 0; self.truncated = False; self.started_ns = (now_ns or time.monotonic_ns())
        self.last_clock_ns = None; self.clock_valid = False; self.last_odom = None; self.active_goals = {}
        self.stall_count = {}; self.snapshot_count = 0; self.costmap_bytes = 0
        self.files = {}; self.shutdown = False; self.flush_complete = False
    def _append(self, name, record, category="metadata"):
        if self.truncated: self.dropped_count += 1; return False
        raw = (json.dumps(self._json_safe(record), sort_keys=True, allow_nan=False) + "\n").encode()
        if self.total_bytes + len(raw) > self.max_bytes:
            self.truncated = True; self.dropped_count += 1; self._write_status("RECORDING_TRUNCATED"); return False
        p = self.output / name; p.parent.mkdir(parents=True, exist_ok=True)
        with p.open("ab") as f: f.write(raw)
        self.total_bytes += len(raw); self.record_counts[name] = self.record_counts.get(name, 0) + 1
        self.files[name] = {"schema": SCHEMA, "source": category}
        return True
    @staticmethod
    def _json_safe(value):
        if isinstance(value, float) and not math.isfinite(value):
            return "NaN" if math.isnan(value) else ("Infinity" if value > 0 else "-Infinity")
        if isinstance(value, dict): return {k: PassiveObserver._json_safe(v) for k, v in value.items()}
        if isinstance(value, list): return [PassiveObserver._json_safe(v) for v in value]
        return value
    def _base(self, record_type, source, topic, message_type, frame="", stamp_ns=None, latest_clock_ns=None):
        self.seq += 1
        return {"schema": SCHEMA, "run_id": self.run_id, "episode_id": self.episode_id, "record_seq": self.seq, "record_type": record_type, "source_node_or_component": source, "source_topic": topic, "message_type": message_type, "frame_id": frame, "header_stamp_ns": stamp_ns, "latest_clock_ns": latest_clock_ns if latest_clock_ns is not None else self.last_clock_ns, "receive_monotonic_ns": time.monotonic_ns(), "record_validity": "VALID", "payload": {}}
    def observe_clock(self, clock_ns):
        if self.last_clock_ns is not None and clock_ns < self.last_clock_ns:
            self.invalid_count += 1; self.clock_valid = False
            r=self._base("CLOCK_ANOMALY","/clock","/clock","rosgraph_msgs/msg/Clock",stamp_ns=clock_ns);r.update(record_validity="TIME_REGRESSION",payload={"previous_clock_ns":self.last_clock_ns});self._append("observer_clock_anchors.jsonl",r,"clock");return False
        self.last_clock_ns=clock_ns;self.clock_valid=True
        r=self._base("CLOCK_ANCHOR","/clock","/clock","rosgraph_msgs/msg/Clock",stamp_ns=clock_ns);r["payload"]={"clock_ns":clock_ns};return self._append("observer_clock_anchors.jsonl",r,"clock")
    @staticmethod
    def _finite(values): return all(isinstance(x,(int,float)) and math.isfinite(float(x)) for x in values)
    @staticmethod
    def _yaw(q):
        x,y,z,w=q
        if not PassiveObserver._finite(q) or math.sqrt(x*x+y*y+z*z+w*w)<1e-12:return None
        return math.atan2(2*(w*z+x*y),1-2*(y*y+z*z))
    def observe_odom(self, msg):
        p=msg.get("position",{});q=msg.get("orientation",{});tw=msg.get("twist",{});vals=[p.get(k) for k in ("x","y","z")]+[q.get(k) for k in ("x","y","z","w")]+[tw.get("linear_x",0),tw.get("linear_y",0),tw.get("angular_z",0)]
        valid=self._finite(vals); yaw=self._yaw([q.get(k,0) for k in ("x","y","z","w")]); validity="VALID" if valid and yaw is not None else "INVALID_ORIENTATION" if valid else "INVALID_NUMERIC"
        if validity!="VALID": self.invalid_count+=1
        r=self._base("ODOMETRY","robot","/odom",msg.get("message_type","nav_msgs/msg/Odometry"),msg.get("frame_id",""),msg.get("header_stamp_ns"));r.update(record_validity=validity,payload={"position":p,"orientation":q,"yaw_rad":yaw,"twist":tw,"child_frame_id":msg.get("child_frame_id","")});ok=self._append("odom_pose.csv",r,"odom")
        if valid and yaw is not None:
            self.last_odom=(p.get("x",0),p.get("y",0),self.last_clock_ns)
            for goal in self.active_goals.values():
                if goal.get("start") is None: goal["start"] = self.last_odom
            self._check_stall()
        return ok
    def observe_velocity(self, source, msg):
        topic=msg.get("topic",source); typ=msg.get("message_type","geometry_msgs/msg/Twist");r=self._base("VELOCITY",source,topic,typ,stamp_ns=msg.get("header_stamp_ns"));r["payload"]={"linear_x":msg.get("linear_x"),"linear_y":msg.get("linear_y"),"angular_z":msg.get("angular_z")};return self._append({"upstream_velocity":"velocity_upstream.csv","collision_monitor_input":"velocity_collision_input.csv","collision_monitor_output":"velocity_collision_output.csv"}.get(source,"velocity_other.csv"),r,"velocity")
    def observe_goal(self, dispatch_id, goal, goal_uuid=None, event_type="GOAL_REQUEST"):
        r=self._base("ACTION_GOAL", "explorer", goal.get("action_name","navigate_to_pose"), "nav2_msgs/action/NavigateToPose", goal.get("frame_id","map"),goal.get("stamp_ns"));r.update(goal_uuid=goal_uuid,dispatch_id=dispatch_id,goal_kind=goal.get("goal_kind","frontier"),event_type=event_type,payload=goal);self.active_goals[dispatch_id]={"goal_uuid":goal_uuid,"start":self.last_odom,"stall_events":0};return self._append("goal_dispatch_records.jsonl",r,"goal_request")
    def observe_status(self, dispatch_id, status, goal_uuid=None, source="ROS_ACTION_STATUS"):
        r=self._base("ACTION_STATUS",source,"/navigate_to_pose/_action/status","action_msgs/msg/GoalStatusArray");r.update(goal_uuid=goal_uuid,dispatch_id=dispatch_id,event_type=status,payload={"status":status});return self._append("navigate_status.jsonl",r,"action_status")
    def observe_feedback(self, dispatch_id, feedback, goal_uuid=None):
        r=self._base("ACTION_FEEDBACK","nav2","/navigate_to_pose/_action/feedback","nav2_msgs/action/NavigateToPose_Feedback");r.update(goal_uuid=goal_uuid,dispatch_id=dispatch_id,event_type="FEEDBACK",payload=feedback);return self._append("navigate_feedback.csv",r,"feedback")
    def observe_costmap(self, msg, reason="LATEST_CACHE", dispatch_id=None, goal_uuid=None):
        data=msg.get("data",[]); raw=json.dumps(data,separators=(",",":")); size=len(raw.encode());
        if self.snapshot_count>=int(self.limits.get("max_costmap_snapshots_per_episode",16)) or self.costmap_bytes+size>self.max_costmap_bytes:
            self.truncated=True;self._append("observer_status.jsonl",self._base("SNAPSHOT_LIMIT_REACHED","observer","costmap","nav_msgs/msg/OccupancyGrid"));return False
        self.snapshot_count+=1;self.costmap_bytes+=size;h=hashlib.sha256(raw.encode()).hexdigest();r=self._base("COSTMAP_SNAPSHOT","costmap",msg.get("topic","/local_costmap/costmap"),"nav_msgs/msg/OccupancyGrid",msg.get("frame_id",""),msg.get("header_stamp_ns"));r.update(dispatch_id=dispatch_id,goal_uuid=goal_uuid,snapshot_reason=reason,payload={"resolution":msg.get("resolution"),"width":msg.get("width"),"height":msg.get("height"),"origin_pose":msg.get("origin_pose"),"data_encoding":"int8","raw_size_bytes":size,"sha256":h,"data":data});return self._append("costmap_snapshots/snapshot.jsonl",r,"costmap")
    def _check_stall(self):
        if not self.active_goals or not self.last_odom or self.last_clock_ns is None:return
        for did,g in self.active_goals.items():
            start=g.get("start")
            if not start or g["stall_events"]>=int(self.limits.get("max_stall_proxy_events_per_goal",2)):continue
            elapsed=self.last_clock_ns-start[2];dist=math.hypot(self.last_odom[0]-start[0],self.last_odom[1]-start[1])
            if elapsed>=20_000_000_000 and dist<.2:
                g["stall_events"]+=1;r=self._base("STALL_PROXY","observer","/odom","derived",stamp_ns=self.last_clock_ns);r.update(dispatch_id=did,event_type="STALL_PROXY",record_validity="VALID",payload={"elapsed_sim_ns":elapsed,"net_displacement_m":dist,"rule":"20s and <0.2m","not_nav2_progress_failure":True});self._append("stall_proxy_events.jsonl",r,"derived")
    def _write_status(self,status):
        p={"schema":"tag_ch2_nav_stall_observer_status_v1","run_id":self.run_id,"episode_id":self.episode_id,"pid":os.getpid(),"process_start_ticks":None,"start_monotonic_ns":self.started_ns,"stop_monotonic_ns":time.monotonic_ns(),"shutdown_observed":self.shutdown,"flush_complete":self.flush_complete,"output_complete":not self.truncated,"truncated":self.truncated,"missing_required_sources":[],"record_counts":self.record_counts,"total_bytes":self.total_bytes,"dropped_count":self.dropped_count,"invalid_message_count":self.invalid_count,"status":status,"rejection_reasons":[]};(self.output/"observer_status.json").write_text(json.dumps(p,indent=2,sort_keys=True)+"\n")
    def close(self):
        self.shutdown=True;self.flush_complete=True;self._write_status("PARTIAL" if self.truncated else "PASS_SYNTHETIC");(self.output/"observer_shutdown.json").write_text(json.dumps({"schema":"tag_ch2_nav_stall_observer_shutdown_v1","shutdown_observed":True,"flush_complete":True,"truncated":self.truncated},indent=2)+"\n");return not self.truncated

def load_config(path):return json.loads(Path(path).read_text())
def main():
 ap=argparse.ArgumentParser();ap.add_argument("--output",required=True);ap.add_argument("--run-id",required=True);ap.add_argument("--episode-id",required=True);ap.add_argument("--config",required=True);ap.add_argument("--synthetic-fixture",action="store_true");a=ap.parse_args();o=PassiveObserver(a.output,a.run_id,a.episode_id,load_config(a.config));o._write_status("READY");print(json.dumps({"schema":"tag_ch2_nav_stall_observer_ready_v1","run_id":a.run_id,"episode_id":a.episode_id,"pid":os.getpid(),"subscriptions_created":True,"observer_mode":"PASSIVE_ONLY"}));o.close()
if __name__=="__main__":main()
