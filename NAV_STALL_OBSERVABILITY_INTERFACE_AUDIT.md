# Navigation stall observability interface audit

Status values are intentionally separated: `SOURCE_VERIFIED`, `DEPLOYMENT_CONFIG_VERIFIED`, `RUNTIME_VERIFIED`, `REQUIRES_RUNTIME_VERIFICATION`, `NOT_AVAILABLE`.

| Source | Static finding | Status | Boundary |
|---|---|---|---|
| Explorer `GoalDispatchRequest` / `frontier_explorer_node.cpp:1689-1714` | Complete `PoseStamped` is copied into `NavigateToPose::Goal`; retained P01 logs only contain x/y dispatch values | SOURCE_VERIFIED; runtime pose `REQUIRES_RUNTIME_VERIFICATION` | No Explorer change in this task |
| Goal UUID | Explorer logs accepted and terminal UUID at lines 1724/1784; request precedes UUID assignment | SOURCE_VERIFIED | Request records may have `goal_uuid=null` |
| NavigateToPose feedback/status | Jazzy type is `nav2_msgs/action/NavigateToPose`; passive action feedback/status endpoints are `/navigate_to_pose/_action/feedback` and `/navigate_to_pose/_action/status` | SOURCE_VERIFIED; publisher/QoS `REQUIRES_RUNTIME_VERIFICATION` | No ActionClient is created |
| Odometry | Existing collector subscribes to `/odom` as `nav_msgs/msg/Odometry` | SOURCE_VERIFIED; runtime publisher `REQUIRES_RUNTIME_VERIFICATION` | Frame and timestamps are retained |
| Global/local Costmap | Explorer config uses `/global_costmap/costmap` and `/local_costmap/costmap`, `nav_msgs/msg/OccupancyGrid`, reliable depth 10/inherited local QoS | DEPLOYMENT_CONFIG_VERIFIED; runtime graph `REQUIRES_RUNTIME_VERIFICATION` | No costmap update is changed |
| Velocity chain | No repository configuration proves upstream, Collision Monitor input/output, or robot-controller remappings | REQUIRES_RUNTIME_VERIFICATION | Null topic bindings remain null; no fabricated `/cmd_vel` claim |
| `/clock` | Collector uses ROS clock readiness; observer stores latest clock separately from message stamp | SOURCE_VERIFIED; runtime publisher `REQUIRES_RUNTIME_VERIFICATION` | Clock regression is recorded |

E1 currently starts the metrics Collector before Explorer Start and checks readiness. This task does not alter that order or grant runtime execution permission. `REAL_NAV2_TOPIC_GRAPH=NOT_VERIFIED` and `REAL_VELOCITY_CHAIN=NOT_VERIFIED` remain required G5 checks.
