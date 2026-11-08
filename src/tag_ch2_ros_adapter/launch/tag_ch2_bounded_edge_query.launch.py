from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    """Run the bounded, strictly serial B3 planner-query diagnostic."""
    arguments = [
        DeclareLaunchArgument("required_source_revision"),
        DeclareLaunchArgument("output_directory"),
        DeclareLaunchArgument("occupancy_topic", default_value="/map"),
        DeclareLaunchArgument(
            "raw_cost_topic", default_value="/global_costmap/costmap_raw"
        ),
        DeclareLaunchArgument(
            "candidate_topic", default_value="/explore/tag_ch2/frontier_batch"
        ),
        DeclareLaunchArgument("relation_mode", default_value="deterministic"),
        DeclareLaunchArgument("max_queries", default_value="5"),
        DeclareLaunchArgument("server_wait_timeout_s", default_value="5.0"),
        DeclareLaunchArgument("query_deadline_s", default_value="10.0"),
        DeclareLaunchArgument("cleanup_timeout_s", default_value="5.0"),
        DeclareLaunchArgument("preparation_timeout_s", default_value="30.0"),
        DeclareLaunchArgument("total_deadline_s", default_value="60.0"),
    ]
    node = Node(
        package="tag_ch2_ros_adapter",
        executable="tag_ch2_single_edge_query",
        name="tag_ch2_bounded_edge_query",
        output="screen",
        parameters=[
            {
                "use_sim_time": True,
                "required_source_revision": LaunchConfiguration(
                    "required_source_revision"
                ),
                "output_directory": LaunchConfiguration("output_directory"),
                "occupancy_topic": LaunchConfiguration("occupancy_topic"),
                "raw_cost_topic": LaunchConfiguration("raw_cost_topic"),
                "candidate_topic": LaunchConfiguration("candidate_topic"),
                "relation_mode": LaunchConfiguration("relation_mode"),
                "max_queries": LaunchConfiguration("max_queries"),
                "server_wait_timeout_s": LaunchConfiguration(
                    "server_wait_timeout_s"
                ),
                "query_deadline_s": LaunchConfiguration("query_deadline_s"),
                "cleanup_timeout_s": LaunchConfiguration("cleanup_timeout_s"),
                "preparation_timeout_s": LaunchConfiguration(
                    "preparation_timeout_s"
                ),
                "total_deadline_s": LaunchConfiguration("total_deadline_s"),
            }
        ],
    )
    return LaunchDescription(arguments + [node])
