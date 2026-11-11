from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    """Launch the passive D-Fix-3.1 baseline-preview probe only."""
    return LaunchDescription(
        [
            DeclareLaunchArgument("required_source_revision"),
            DeclareLaunchArgument("output_directory"),
            DeclareLaunchArgument("duration_s", default_value="45.0"),
            DeclareLaunchArgument("planning_horizon", default_value="3"),
            Node(
                package="tag_ch2_ros_adapter",
                executable="tag_ch2_readonly_decision_probe",
                name="tag_ch2_readonly_decision_probe",
                output="screen",
                parameters=[
                    {
                        "use_sim_time": True,
                        "required_source_revision": LaunchConfiguration(
                            "required_source_revision"
                        ),
                        "output_directory": LaunchConfiguration("output_directory"),
                        "duration_s": LaunchConfiguration("duration_s"),
                        "planning_horizon": LaunchConfiguration("planning_horizon"),
                    }
                ],
            ),
        ]
    )
