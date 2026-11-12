# TAG_CH2-D-Fix-3.2-C-LAUNCH-FIX-1 报告

## 结论

已修复真实 probe launch 参数类型适配，具备重新执行 REAL-VERIFY-R2 的前提条件。

## 根因与修改

`LaunchConfiguration` 默认产生字符串；原 launch 将其直接放入 `parameters`，而节点用 `declare_parameter<std::int64_t>` 声明 `run_id`，导致真实 launch 在构造节点前失败。

`tag_ch2_real_decision_probe.launch.py` 现使用 `ParameterValue` 显式适配所有 launch 传递项：`run_id` 为整数；`enable_real_query`、`planner_use_start` 为布尔；九个超时/周期/age 参数为浮点；revision、目录、话题、Action 和 planner ID 为字符串。默认 `enable_real_query=false` 未改变。未改动 C++ 参数定义、Admission、currency、DP、Action 生命周期或探索器。

## Jazzy Debug 验证

- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`；在 `/tmp/lfix` 构建 `frontier_exploration_ros2`、`tag_ch2_path_refinement`、`tag_ch2_ros_adapter`，Debug、`BUILD_TESTING=ON`，成功。
- 已检查实际安装文件：`/tmp/lfix/install/tag_ch2_ros_adapter/share/tag_ch2_ros_adapter/launch/tag_ch2_real_decision_probe.launch.py` 含 `ParameterValue`。
- 实际入口：
  `ros2 launch tag_ch2_ros_adapter tag_ch2_real_decision_probe.launch.py required_source_revision:=43c2d60b926190d615670d38f7d765124f42b037 output_directory:=/tmp/lfix_audit run_id:=3201 enable_real_query:=false planner_use_start:=true prepare_timeout_s:=0.2`
- 节点成功声明参数并输出 `probe ready; enable_real_query=false`，随后因无正式输入在 0.2 秒准备期限有界退出；无参数类型错误。
- 审计 JSON：`state=EVIDENCE_FINALIZED`、`received` 均为零、`real_action_attempted=false`、`achieved_verification_level=NOT_VERIFIED`，证明验证节点 Action 提交数为零。

本次证据为 `SYNTHETIC_TEST`（无正式候选输入）；未执行真实 `ComputePathToPose`。外部容器目录未纳入 Git。探索器仓库未修改。
