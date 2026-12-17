from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument("required_source_revision", default_value=""),
        DeclareLaunchArgument("output_directory", default_value=""),
        DeclareLaunchArgument("run_id", default_value="1"),
        DeclareLaunchArgument("max_candidates", default_value="4"),
        DeclareLaunchArgument("planning_horizon", default_value="3"),
        DeclareLaunchArgument("candidate_gain_exponent", default_value="0.0"),
        DeclareLaunchArgument("full_plancost_episode_query_budget", default_value="0"),
        DeclareLaunchArgument("full_plancost_max_decision_requests", default_value="15"),
        Node(
            package="tag_ch2_ros_adapter",
            executable="tag_ch2_online_decision_node",
            name="tag_ch2_online_decision_node",
            output="screen",
            parameters=[{
                "use_sim_time": True,
                "required_source_revision": LaunchConfiguration("required_source_revision"),
                "output_directory": LaunchConfiguration("output_directory"),
                "run_id": ParameterValue(LaunchConfiguration("run_id"), value_type=int),
                "tag_ch2_selection_strategy": "FULL_PLANCOST_DA_DIRECTION_V1",
                "planner_action_name": "/compute_path_to_pose",
                "planner_id": "GridBased",
                "planner_use_start": True,
                "max_candidates": ParameterValue(LaunchConfiguration("max_candidates"), value_type=int),
                "planning_horizon": ParameterValue(LaunchConfiguration("planning_horizon"), value_type=int),
                "query_budget": 3,
                "full_plancost_episode_query_budget": ParameterValue(
                    LaunchConfiguration("full_plancost_episode_query_budget"), value_type=int),
                "full_plancost_max_decision_requests": ParameterValue(
                    LaunchConfiguration("full_plancost_max_decision_requests"), value_type=int),
                "dp_budget": 32,
                "phase1_alpha": 0.4,
                "relative_cost_slack": 0.1,
                "orientation_weight": 0.2,
                "distance_weight": 1.0,
                "sensor_range_m": 0.0,
                "gain_exponent": 0.0,
                "candidate_gain_exponent": ParameterValue(
                    LaunchConfiguration("candidate_gain_exponent"), value_type=float),
                "cost_epsilon": 1.0e-9,
                "corridor_half_width_m": 0.5,
                "occupied_threshold": 65,
                "risk_weight_occupied": 0.4,
                "risk_weight_unknown": 0.2,
                "risk_weight_navigation_cost": 0.4,
                "decision_cycle_duration_s": 120.0,
                "cost_max_age_s": 120.0,
                "risk_max_age_s": 24.0,
                "prepare_timeout_s": 30.0,
                "server_wait_timeout_s": 5.0,
                "query_deadline_s": 10.0,
                "cleanup_timeout_s": 5.0,
                "oracle_query_wait_timeout_s": 16.0,
                "oracle_cleanup_wait_timeout_s": 6.0,
            }],
        ),
    ])
