from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    """Start only the passive B2-CLOSEOUT-2 joint-snapshot validator."""
    return LaunchDescription(
        [
            DeclareLaunchArgument("occupancy_topic", default_value="/map"),
            DeclareLaunchArgument(
                "raw_cost_topic", default_value="/global_costmap/costmap_raw"
            ),
            DeclareLaunchArgument(
                "candidate_topic", default_value="/explore/tag_ch2/frontier_batch"
            ),
            DeclareLaunchArgument("required_source_revision"),
            DeclareLaunchArgument("output_directory"),
            DeclareLaunchArgument("duration_s", default_value="45.0"),
            Node(
                package="tag_ch2_ros_adapter",
                executable="tag_ch2_joint_snapshot_validator",
                name="tag_ch2_joint_snapshot_validator",
                output="screen",
                parameters=[
                    {
                        "use_sim_time": True,
                        "occupancy_topic": LaunchConfiguration("occupancy_topic"),
                        "raw_cost_topic": LaunchConfiguration("raw_cost_topic"),
                        "candidate_topic": LaunchConfiguration("candidate_topic"),
                        "required_source_revision": LaunchConfiguration(
                            "required_source_revision"
                        ),
                        "output_directory": LaunchConfiguration("output_directory"),
                        "duration_s": LaunchConfiguration("duration_s"),
                    }
                ],
            ),
        ]
    )
