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
                "dp_budget": ParameterValue(LaunchConfiguration("dp_budget"), value_type=int),
                "phase1_alpha": ParameterValue(LaunchConfiguration("phase1_alpha"), value_type=float),
                "tag_ch2_selection_strategy": LaunchConfiguration("tag_ch2_selection_strategy"),
                "distance_weight": 1.0,
                "sensor_range_m": 1.5,
                "gain_exponent": 1.0,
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
