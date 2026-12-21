from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument("required_source_revision", default_value=""),
        DeclareLaunchArgument("output_directory", default_value=""),
        DeclareLaunchArgument("raw_costmap_pair_observability_enabled", default_value="false"),
        DeclareLaunchArgument("lightweight_raw_cost_currency_enabled", default_value="false"),
        DeclareLaunchArgument("run_id", default_value="1"),
        DeclareLaunchArgument("max_candidates", default_value="12"),
        DeclareLaunchArgument("planning_horizon", default_value="4"),
        DeclareLaunchArgument("query_budget", default_value="3"),
        DeclareLaunchArgument("episode_query_budget", default_value="450"),
        DeclareLaunchArgument("dp_budget", default_value="32"),
        DeclareLaunchArgument("phase1_alpha", default_value="0.4"),
        DeclareLaunchArgument("tag_ch2_selection_strategy", default_value="two_stage_ours"),
        DeclareLaunchArgument("distance_weight", default_value="1.0"),
        DeclareLaunchArgument("sensor_range_m", default_value="1.5"),
        DeclareLaunchArgument("gain_exponent", default_value="1.0"),
        DeclareLaunchArgument("candidate_gain_exponent", default_value="0.0"),
        DeclareLaunchArgument("relative_cost_slack", default_value="0.1"),
        DeclareLaunchArgument("path_tangent", default_value="false"),
        DeclareLaunchArgument("reverse_guard", default_value="false"),
        DeclareLaunchArgument("da_direction_gate", default_value="false"),
        DeclareLaunchArgument("reserve_largest_frontier", default_value="false"),
        DeclareLaunchArgument("orientation_weight", default_value="0.2"),
        DeclareLaunchArgument("full_plancost_episode_query_budget", default_value="0"),
        DeclareLaunchArgument("full_plancost_max_decision_requests", default_value="15"),
        DeclareLaunchArgument("tag_ch2_enabled", default_value="true"),
        Node(
            package="tag_ch2_ros_adapter",
            executable="tag_ch2_online_decision_node",
            name="tag_ch2_online_decision_node",
            output="screen",
            parameters=[{
                "use_sim_time": True,
                "lightweight_raw_cost_currency_enabled": ParameterValue(
                    LaunchConfiguration("lightweight_raw_cost_currency_enabled"), value_type=bool),
                "run_id": ParameterValue(LaunchConfiguration("run_id"), value_type=int),
                "required_source_revision": LaunchConfiguration("required_source_revision"),
                "output_directory": LaunchConfiguration("output_directory"),
                "raw_costmap_pair_observability_enabled": ParameterValue(
                    LaunchConfiguration("raw_costmap_pair_observability_enabled"), value_type=bool),
                "planner_action_name": "/compute_path_to_pose",
                "planner_id": "GridBased",
                "planner_use_start": True,
                "max_candidates": ParameterValue(LaunchConfiguration("max_candidates"), value_type=int),
                "planning_horizon": ParameterValue(LaunchConfiguration("planning_horizon"), value_type=int),
                "query_budget": ParameterValue(LaunchConfiguration("query_budget"), value_type=int),
                "episode_query_budget": ParameterValue(LaunchConfiguration("episode_query_budget"), value_type=int),
                "full_plancost_episode_query_budget": ParameterValue(
                    LaunchConfiguration("full_plancost_episode_query_budget"), value_type=int),
                "full_plancost_max_decision_requests": ParameterValue(
                    LaunchConfiguration("full_plancost_max_decision_requests"), value_type=int),
                "dp_budget": ParameterValue(LaunchConfiguration("dp_budget"), value_type=int),
                "phase1_alpha": ParameterValue(LaunchConfiguration("phase1_alpha"), value_type=float),
                "tag_ch2_selection_strategy": LaunchConfiguration("tag_ch2_selection_strategy"),
                "distance_weight": ParameterValue(LaunchConfiguration("distance_weight"), value_type=float),
                "sensor_range_m": ParameterValue(LaunchConfiguration("sensor_range_m"), value_type=float),
                "gain_exponent": ParameterValue(LaunchConfiguration("gain_exponent"), value_type=float),
                "candidate_gain_exponent": ParameterValue(
                    LaunchConfiguration("candidate_gain_exponent"), value_type=float),
                "relative_cost_slack": ParameterValue(
                    LaunchConfiguration("relative_cost_slack"), value_type=float),
                "path_tangent": ParameterValue(LaunchConfiguration("path_tangent"), value_type=bool),
                "reverse_guard": ParameterValue(LaunchConfiguration("reverse_guard"), value_type=bool),
                "da_direction_gate": ParameterValue(LaunchConfiguration("da_direction_gate"), value_type=bool),
                "reserve_largest_frontier": ParameterValue(LaunchConfiguration("reserve_largest_frontier"), value_type=bool),
                "orientation_weight": ParameterValue(
                    LaunchConfiguration("orientation_weight"), value_type=float),
                "cost_epsilon": 1.0e-9,
                "corridor_half_width_m": 0.5,
                "occupied_threshold": 65,
                "risk_weight_occupied": 0.4,
                "risk_weight_unknown": 0.2,
                "risk_weight_navigation_cost": 0.4,
                "decision_cycle_duration_s": 24.0,
                "cost_max_age_s": 24.0,
                "risk_max_age_s": 24.0,
                "prepare_timeout_s": 5.0,
                "server_wait_timeout_s": 5.0,
                "query_deadline_s": 10.0,
                "cleanup_timeout_s": 5.0,
                "oracle_query_wait_timeout_s": 16.0,
                "oracle_cleanup_wait_timeout_s": 6.0,
                "decision_cycle_duration_s": 24.0,
            }],
        ),
    ])
