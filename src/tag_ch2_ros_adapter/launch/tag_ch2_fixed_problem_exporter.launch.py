"""Passive C1 capture. All substitutions have explicit ROS parameter types."""
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def generate_launch_description():
    defaults = {
        'required_source_revision': ('', str),
        'output_directory': ('/tmp/tag_ch2_c1', str),
        'occupancy_topic': ('/map', str),
        'raw_cost_topic': ('/global_costmap/costmap_raw', str),
        'candidate_topic': ('/explore/tag_ch2/frontier_batch', str),
        'use_sim_time': ('true', bool), 'run_id': ('1', int),
        'max_exported_problems': ('3', int), 'capture_duration_s': ('90.0', float),
        'capture_sampling_mode': ('LEGACY_SNAPSHOT_BASED', str),
        'planning_horizon': ('3', int), 'max_candidates': ('12', int),
        'planner_action_name': ('/compute_path_to_pose', str),
        'planner_id': ('GridBased', str), 'planner_use_start': ('true', bool),
        'planner_configuration_source': ('controlled_node_parameters', str),
        'planner_configuration_version': ('1', int),
        'endpoint_policy': ('REQUEST_ENDPOINT_ADJUSTED', str),
        'distance_weight': ('1.0', float), 'sensor_range_m': ('0.0', float),
        'gain_exponent': ('0.0', float), 'start_tolerance_m': ('0.0', float),
        'goal_tolerance_m': ('0.0', float), 'cost_epsilon': ('1e-9', float),
        'corridor_half_width_m': ('0.5', float), 'occupied_threshold': ('65', int),
        'risk_weight_occupied': ('0.4', float), 'risk_weight_unknown': ('0.2', float),
        'risk_weight_navigation_cost': ('0.4', float),
        'max_candidate_map_time_delta_s': ('2.0', float),
        'max_occupancy_age_s': ('5.0', float), 'max_cost_age_s': ('5.0', float),
        'max_map_time_delta_s': ('2.0', float), 'future_tolerance_s': ('0.25', float),
    }
    return LaunchDescription([
        *[DeclareLaunchArgument(k, default_value=d) for k, (d, _) in defaults.items()],
        Node(package='tag_ch2_ros_adapter', executable='tag_ch2_fixed_problem_exporter',
             output='screen', parameters=[{
                 k: ParameterValue(LaunchConfiguration(k), value_type=t)
                 for k, (_, t) in defaults.items()}]),
    ])
