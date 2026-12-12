# TAG_CH2-CH2-S0-MEASUREMENT-CHAIN-RECOVERY-AND-MOTION-FAIRNESS-VERIFY matrix

| Requirement | Production entry / implementation | Required observation and assertion | Status |
|---|---|---|---|
| A Gazebo Pose_V and pre-Start gate | `run_ch2_formal_bookstore.sh` → E2 → `run_e1_online.sh` → `read_gazebo_entity_pose.py` | Unique stamped current entity, finite pose, frozen S0 error, Start ordering, fail closed; real evidence | NOT_RUN |
| B motion parity | three Explorer YAML, Explorer defaults, Bookstore Nav2 launch/config, historical readbacks | Common values/defaults/plugin/smoother/monitor/robot constraints with historical identity | NOT_RUN |
| C velocity observation | E2 → E1 → `nav_stall_observer.py` | Odometry and three real velocity topics, status, truncation and overhead | NOT_RUN |
| D motion metrics | Historical `odom_pose.jsonl` and Action traces | Same threshold, speed and stationary classes, missing data | NOT_IMPLEMENTED |
| E decision intervals | Historical 98203 decision traces | Query intervals and gap limits; no unsupported attribution | NOT_RUN |
| F ROI and map | real Collector and fixed ROI evaluator | Full map snapshots, TF, Gazebo pose, qualified overlay and coverage | NOT_RUN |
| G production regression | Python, shell, Jazzy Debug, CTest, E2 preflight | Current source and effective configuration tested | NOT_RUN |

This matrix is updated against actual production behavior; a passing helper test alone does not close a real ROS row.
