from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    """One controlled D-Fix-3.2-C decision; querying is opt-in by default."""
    arguments = [
        DeclareLaunchArgument("required_source_revision"),
        DeclareLaunchArgument("output_directory"),
        DeclareLaunchArgument("run_id", default_value="1"),
        DeclareLaunchArgument("enable_real_query", default_value="false"),
        DeclareLaunchArgument("occupancy_topic", default_value="/map"),
        DeclareLaunchArgument(
            "raw_cost_topic", default_value="/global_costmap/costmap_raw"
        ),
        DeclareLaunchArgument(
            "candidate_topic", default_value="/explore/tag_ch2/frontier_batch"
        ),
        DeclareLaunchArgument("planner_action_name", default_value="/compute_path_to_pose"),
        DeclareLaunchArgument("planner_id", default_value="GridBased"),
        DeclareLaunchArgument("planner_use_start", default_value="true"),
        DeclareLaunchArgument("prepare_timeout_s", default_value="30.0"),
        DeclareLaunchArgument("server_wait_timeout_s", default_value="5.0"),
        DeclareLaunchArgument("query_deadline_s", default_value="10.0"),
        DeclareLaunchArgument("cleanup_timeout_s", default_value="5.0"),
        DeclareLaunchArgument("oracle_query_wait_timeout_s", default_value="16.0"),
        DeclareLaunchArgument("oracle_cleanup_wait_timeout_s", default_value="6.0"),
        DeclareLaunchArgument("decision_cycle_duration_s", default_value="24.0"),
        DeclareLaunchArgument("cost_max_age_s", default_value="0.5"),
        DeclareLaunchArgument("risk_max_age_s", default_value="0.5"),
    ]
    parameters = {"use_sim_time": True}
    for name in [
        "required_source_revision", "output_directory", "run_id", "enable_real_query",
        "occupancy_topic", "raw_cost_topic", "candidate_topic", "planner_action_name",
        "planner_id", "planner_use_start", "prepare_timeout_s", "server_wait_timeout_s",
        "query_deadline_s", "cleanup_timeout_s", "oracle_query_wait_timeout_s",
        "oracle_cleanup_wait_timeout_s", "decision_cycle_duration_s", "cost_max_age_s",
        "risk_max_age_s",
    ]:
        parameters[name] = LaunchConfiguration(name)
    return LaunchDescription(arguments + [
        Node(
            package="tag_ch2_ros_adapter",
            executable="tag_ch2_real_decision_probe",
            name="tag_ch2_real_decision_probe",
            output="screen",
            parameters=[parameters],
        )
    ])
