from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument("required_source_revision", default_value=""),
        DeclareLaunchArgument("output_directory", default_value=""),
        Node(
            package="tag_ch2_ros_adapter",
            executable="tag_ch2_online_decision_node",
            name="tag_ch2_online_decision_node",
            output="screen",
            parameters=[{
                "use_sim_time": True,
                "run_id": 1,
                "required_source_revision": LaunchConfiguration("required_source_revision"),
                "output_directory": LaunchConfiguration("output_directory"),
                "planner_action_name": "/compute_path_to_pose",
                "planner_id": "GridBased",
                "planner_use_start": True,
                "max_candidates": 12,
                "planning_horizon": 4,
                "query_budget": 3,
                "dp_budget": 32,
                "phase1_alpha": 0.4,
                "max_refreezes": 0,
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
