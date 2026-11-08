from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    """Run the bounded, strictly serial B3 planner-query diagnostic."""
    arguments = [
        DeclareLaunchArgument("required_source_revision"),
        DeclareLaunchArgument("algorithm_source_revision"),
        DeclareLaunchArgument("output_directory"),
        DeclareLaunchArgument("run_id", default_value=""),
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
        DeclareLaunchArgument("distance_weight", default_value="1.0"),
        DeclareLaunchArgument("sensor_range_m", default_value="0.0"),
        DeclareLaunchArgument("gain_exponent", default_value="0.0"),
        DeclareLaunchArgument(
            "endpoint_policy", default_value="REQUEST_ENDPOINT_ADJUSTED"
        ),
        DeclareLaunchArgument("start_tolerance_m", default_value="0.0"),
        DeclareLaunchArgument("goal_tolerance_m", default_value="0.0"),
        DeclareLaunchArgument("cost_epsilon", default_value="1e-9"),
        DeclareLaunchArgument("corridor_half_width_m", default_value="0.5"),
        DeclareLaunchArgument("occupied_threshold", default_value="65"),
        DeclareLaunchArgument("risk_weight_occupied", default_value="0.4"),
        DeclareLaunchArgument("risk_weight_unknown", default_value="0.2"),
        DeclareLaunchArgument(
            "risk_weight_navigation_cost", default_value="0.4"
        ),
        DeclareLaunchArgument("max_candidates", default_value="12"),
        DeclareLaunchArgument(
            "max_candidate_map_time_delta_ns", default_value="2000000000"
        ),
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
                "algorithm_source_revision": LaunchConfiguration(
                    "algorithm_source_revision"
                ),
                "output_directory": LaunchConfiguration("output_directory"),
                "run_id": LaunchConfiguration("run_id"),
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
                "distance_weight": LaunchConfiguration("distance_weight"),
                "sensor_range_m": LaunchConfiguration("sensor_range_m"),
                "gain_exponent": LaunchConfiguration("gain_exponent"),
                "endpoint_policy": LaunchConfiguration("endpoint_policy"),
                "start_tolerance_m": LaunchConfiguration("start_tolerance_m"),
                "goal_tolerance_m": LaunchConfiguration("goal_tolerance_m"),
                "cost_epsilon": LaunchConfiguration("cost_epsilon"),
                "corridor_half_width_m": LaunchConfiguration(
                    "corridor_half_width_m"
                ),
                "occupied_threshold": LaunchConfiguration("occupied_threshold"),
                "risk_weight_occupied": LaunchConfiguration(
                    "risk_weight_occupied"
                ),
                "risk_weight_unknown": LaunchConfiguration("risk_weight_unknown"),
                "risk_weight_navigation_cost": LaunchConfiguration(
                    "risk_weight_navigation_cost"
                ),
                "max_candidates": LaunchConfiguration("max_candidates"),
                "max_candidate_map_time_delta_ns": LaunchConfiguration(
                    "max_candidate_map_time_delta_ns"
                ),
            }
        ],
    )
    return LaunchDescription(arguments + [node])
