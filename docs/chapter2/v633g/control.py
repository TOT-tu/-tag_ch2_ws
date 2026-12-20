"""Offline exercise of real ControlSession.main, UNIX socket and cleanup, ROS doubled."""
import json
from pathlib import Path
import socket
import sys
import tempfile
from unittest.mock import Mock, patch

if not __debug__:
    raise RuntimeError("Assertions required")
sys.path.insert(0,str(Path(__file__).resolve().parents[3]))
ros=Mock()
with patch.dict(sys.modules, {"rclpy":ros, "frontier_exploration_ros2.srv":Mock(),
                              "std_msgs.msg":Mock()}):
    from scripts.e1 import e1_control_session as control

class ExternalShutdown(Exception):
    pass

def spin(*args, **kwargs):
    ros.ok.return_value=False
    raise ExternalShutdown()

def shutdown():
    if not ros.ok.return_value:
        raise RuntimeError("already shut down")
    ros.ok.return_value=False

with tempfile.TemporaryDirectory() as root:
    path=Path(root)/"test.sock"
    ros.spin_once.side_effect=spin
    ros.shutdown.side_effect=shutdown
    for quit_first in (False,True):
        ros.reset_mock()
        ros.ok.return_value=True
        with socket.socket(socket.AF_UNIX,socket.SOCK_STREAM) as client:
            def init_session():
                if quit_first:
                    client.connect(str(path))
                    client.sendall(b"QUIT\n")
            ros.ok.side_effect=lambda: (init_session(),ros.ok.return_value)[1]
            with patch.object(sys,"argv",["control","--serve","--socket",str(path)]):
                if quit_first:
                    assert control.main()==0
                    assert json.loads(client.recv(1024))=={"ok":True}
                    ros.spin_once.assert_not_called()
                    print("QUIT socket response OK, orderly exit")
                else:
                    try:
                        control.main()
                    except RuntimeError as exc:
                        assert str(exc)=="already shut down" and isinstance(exc.__context__,ExternalShutdown)
                        print("external shutdown followed by second shutdown in finally")
                    else:
                        raise AssertionError("expected duplicate shutdown")
            ros.shutdown.assert_called_once()
            ros.create_node.return_value.destroy_node.assert_called_once()
