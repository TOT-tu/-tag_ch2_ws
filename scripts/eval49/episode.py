"""Single container, one request and one Start."""
from pathlib import Path
import time
import rclpy
from rclpy.utilities import get_rmw_implementation_identifier
from contracts import DOC,read,require,validate_request
from runtime import E,Processes,benchmark,collectors,pose_gate,guards,save,trace
from adapters import METHODS
from response import lifecycle


def main():
    r = read(E/'request.json')
    cfg = validate_request(r)
    lock = read(DOC/'v647/release.json')
    a,x = (('3ddaef61fe51986ed3ae5f58af3bc4f7102c25a1','4f3ef6f4c329c3103f03750f5b693da1f17d2ed7')
           if r['method']=='O12' else (lock['algorithm'],lock['explorer']))
    manifest = guards.validate_manifest(Path('/validation')/'deployment_manifest.json',a,x)
    actual = get_rmw_implementation_identifier()
    trace('ENV',actual_rmw=actual,configured_rmw='default',algorithm=a,explorer=x)
    require(actual=='rmw_fastrtps_cpp','RMW')
    stack = Processes()
    try:
        benchmark(stack,r,cfg)
        rclpy.init()
        collectors(stack,r['episode_id'],a)
        adapter = METHODS[r['method']](stack,r)
        adapter.prepare(manifest)
        pose_gate(r,cfg,a)
        trace("READINESS_RPC",warnings=lifecycle(E))
        if r['status']=='NO_START' and r['method']=='WFD':
            adapter.gate(probe_only=True)
            adapter.node.destroy_node()
            trace('NOT_SENT')
            return
        if r['status']=='NO_START':
            adapter.wait(adapter.discovered)
            adapter.spin()
            guards.check_service_provider('/control_exploration',
                'frontier_exploration_ros2/srv/ControlExploration','/frontier_explorer')
            adapter.spin()
            if adapter.goals or adapter.events:
                raise ValueError('PRESTART_ACTION')
            adapter.control.server.close()
            adapter.control.node.destroy_node()
            adapter.node.destroy_node()
            trace('NOT_SENT')
            return
        adapter.gate()
        try:
            trace('START_ATTEMPT')
            reason = adapter.run()
            trace('END',reason=reason)
        finally:
            adapter.stop()
            trace('STOP_CONFIRMED')
        adapter.wait(adapter.idle,5)
        save('actions.json',adapter.goals)
        adapter.node.destroy_node()
        stack.check()
        trace("FINAL_RPC",warnings=lifecycle(E))
    finally:
        if rclpy.ok():
            rclpy.shutdown()
        stack.close()
    save('result.json',dict(reason=reason,episode_id=r['episode_id']))


if __name__=='__main__':
    main()
