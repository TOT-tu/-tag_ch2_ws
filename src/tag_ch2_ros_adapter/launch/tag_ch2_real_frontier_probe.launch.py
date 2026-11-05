from pathlib import Path
from typing import Any

import yaml
from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, OpaqueFunction
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def _shared_explorer_parameters(path_value: str) -> dict[str, Any]:
    path = Path(path_value).expanduser()
    if not path.exists():
        raise FileNotFoundError(f"explorer parameter file does not exist: {path}")
    with path.open("r", encoding="utf-8") as stream:
        document = yaml.safe_load(stream) or {}
    result: dict[str, Any] = {}
    wildcard = document.get("/**", {}).get("ros__parameters", {})
    explorer = document.get("frontier_explorer", {}).get("ros__parameters", {})
    if isinstance(wildcard, dict):
        result.update(wildcard)
    if isinstance(explorer, dict):
        result.update(explorer)
    return result


def _actions(context):
    parameters = _shared_explorer_parameters(
        LaunchConfiguration("explorer_params_file").perform(context)
    )
    parameters.update(
        {
            "use_sim_time": True,
            "observation_count": LaunchConfiguration("observation_count"),
            "probe_timeout_s": LaunchConfiguration("probe_timeout_s"),
            "output_directory": LaunchConfiguration("output_directory"),
        }
    )
    return [
        Node(
            package="tag_ch2_ros_adapter",
            executable="tag_ch2_real_frontier_probe",
            name="tag_ch2_real_frontier_probe",
            output="screen",
            parameters=[parameters],
        )
    ]


def generate_launch_description():
    default_params = (
        Path(get_package_share_directory("frontier_exploration_ros2"))
        / "config"
        / "params.yaml"
    )
    return LaunchDescription(
        [
            DeclareLaunchArgument(
                "explorer_params_file", default_value=str(default_params)
            ),
            DeclareLaunchArgument("observation_count", default_value="3"),
            DeclareLaunchArgument("probe_timeout_s", default_value="30.0"),
            DeclareLaunchArgument(
                "output_directory",
                default_value="/tmp/tag_ch2_b2_2_2_evidence",
            ),
            OpaqueFunction(function=_actions),
        ]
    )
