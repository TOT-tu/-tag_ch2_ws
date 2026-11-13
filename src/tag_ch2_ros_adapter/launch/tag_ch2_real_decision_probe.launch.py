from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def generate_launch_description():
    """One controlled D-Fix-3.2-C decision; querying is opt-in by default."""
    arguments = [
        DeclareLaunchArgument("required_source_revision"),
        DeclareLaunchArgument("output_directory"),
        DeclareLaunchArgument("run_id", default_value="1"),
        DeclareLaunchArgument("enable_real_query", default_value="false"),
        DeclareLaunchArgument("query_budget", default_value="1"),
        DeclareLaunchArgument("max_refreezes", default_value="0"),
        DeclareLaunchArgument("phase1_alpha", default_value="0.4"),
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
    def typed(name, value_type):
        return ParameterValue(LaunchConfiguration(name), value_type=value_type)

    # Launch configurations are strings.  Preserve their declared ROS parameter
    # types so rclcpp's typed declarations receive compatible values.
    parameters = {
        "use_sim_time": True,
        "required_source_revision": typed("required_source_revision", str),
        "output_directory": typed("output_directory", str),
        "run_id": typed("run_id", int),
        "enable_real_query": typed("enable_real_query", bool),
        "query_budget": typed("query_budget", int),
        "max_refreezes": typed("max_refreezes", int),
        "phase1_alpha": typed("phase1_alpha", float),
        "occupancy_topic": typed("occupancy_topic", str),
        "raw_cost_topic": typed("raw_cost_topic", str),
        "candidate_topic": typed("candidate_topic", str),
        "planner_action_name": typed("planner_action_name", str),
        "planner_id": typed("planner_id", str),
        "planner_use_start": typed("planner_use_start", bool),
        "prepare_timeout_s": typed("prepare_timeout_s", float),
        "server_wait_timeout_s": typed("server_wait_timeout_s", float),
        "query_deadline_s": typed("query_deadline_s", float),
        "cleanup_timeout_s": typed("cleanup_timeout_s", float),
        "oracle_query_wait_timeout_s": typed("oracle_query_wait_timeout_s", float),
        "oracle_cleanup_wait_timeout_s": typed("oracle_cleanup_wait_timeout_s", float),
        "decision_cycle_duration_s": typed("decision_cycle_duration_s", float),
        "cost_max_age_s": typed("cost_max_age_s", float),
        "risk_max_age_s": typed("risk_max_age_s", float),
    }
    return LaunchDescription(arguments + [
        Node(
            package="tag_ch2_ros_adapter",
            executable="tag_ch2_real_decision_probe",
            name="tag_ch2_real_decision_probe",
            output="screen",
            parameters=[parameters],
        )
    ])
