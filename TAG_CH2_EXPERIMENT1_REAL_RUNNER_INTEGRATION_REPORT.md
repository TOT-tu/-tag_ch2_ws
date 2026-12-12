# Real Runner Integration Report

状态：`EXPERIMENT1_REAL_RUNNER_OFFLINE_READY`。

`scripts/experiment1/run_experiment1_capture.sh` 已接入 `experiment1_real_runner.py`；runner 能执行静态 production entrypoint review、Bookstore/Corridor preflight、runtime identity preflight、run identity reservation、委托旧 C1 runner、严格 reload/adapt/freeze selection。真实函数 `execute_real_capture` 已将 identity reservation 放在 delegated command 前，将严格 C1 reload 放在采集后。

本任务主入口保持任务级 gate closed：`--real-execution-authorized` 返回 3，不调用 Docker、Gazebo、ROS 或 Explorer。`--plan-real-execution` 只输出带 `--experiment1-mode`、K=8、config ID 和 runtime identity 的委托命令。

身份字段缺少现场 image ID、ACTUAL_RMW、Explorer/control/exporter binary SHA 时状态为 `NOT_VERIFIED`，不能用配置的 RMW 或旧目录代替现场查询。
