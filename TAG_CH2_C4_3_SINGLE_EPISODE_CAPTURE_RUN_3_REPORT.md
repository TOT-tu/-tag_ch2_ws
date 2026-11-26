# TAG_CH2-C4-3-SINGLE-EPISODE-CAPTURE-RUN-3

## 状态

`INCOMPLETE`：已完成本轮授权的受控运行和安全收尾，但没有取得一个满足简化采样范围 `2 <= M <= 4` 的正式案例，因此不授予 Pilot 资格或数据集准入。

## 环境与身份

- 算法仓库最终源码：`79e7192fd2814a503a013712c88b20d9431eafdc`，已推送 `origin/main`。
- Explorer 冻结来源：`37db975e0ec26cba504a194b0d5dad2a22d6d012`；冻结副本未修改。
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- 两次 canonical Jazzy preflight 均退出码 0；部署二进制、参数文件和嵌入 revision 均匹配。
- 正式入口：`scripts/c4/run_c4_3_single_episode_capture.sh`。未使用临时 Docker launcher。

## 诊断与修复

RUN-2 的 `CLOCK_NOT_ADVANCING` 被复核为就绪观测窗口与实际 `/clock` 回调进度之间的错误关联，而非据此推断仿真时钟始终停止。本轮在生产 runner 中记录每次 clock 回调的上一值、最后一次前进的 steady 时间和消息计数；首次消息、重复消息和回退分别不能伪造新鲜度。稳定性检查继续要求完整 Nav2、TF、Costmap 和 NavigateToPose server 就绪。

第一次 RUN-3 正式尝试采用 `ROS_LOCALHOST_ONLY=1`，时钟和 TF 最终可用，但 Nav2 lifecycle 在 `planner_server/change_state` 超时，raw/global/local Costmap 与 NavigateToPose server 未就绪；未发送 Explorer Start，容器清理 PASS。根据授权，仅做一次有具体证据的恢复，将 canonical launcher 恢复至此前 RUN-2 入口使用的 `ROS_LOCALHOST_ONLY=0`，并保留已核实的 XR 环境变量 `LIBGL_ALWAYS_SOFTWARE=0`、`NVIDIA_DRIVER_CAPABILITIES=all`、`QT_X11_NO_MITSHM=1`。

## 真实尝试矩阵

| 尝试 | 结果 | Explorer Start | 导出 | 严格 C1 | 范围合格 | 选中 | 清理 |
|---|---|---:|---:|---:|---:|---:|---|
| 01 `/home/robot/TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_20261126_EP01_RUN3_ATTEMPT_01_200420` | `PRE_START_GATE_BLOCKED` | 0 | 0 | 0 | 0 | 0 | PASS |
| 02 `/home/robot/TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_20261126_EP01_RUN3_ATTEMPT_02_200650` | `NO_ELIGIBLE_CAPTURE` | 1 | 3 | 3 | 0 | 0 | PASS |

第二次尝试达到完整导航就绪并按授权启动唯一 Explorer episode。正式候选批次按实际事件顺序为 `M=1`、`M=5`、`M=7`；三条 Problem 均通过 `validate_c1_problem.py` 的严格重载，但均不满足 `2 <= M <= 4`，所以没有合格案例。Exporter 的 `successful_export_count=3`、`navigate_to_pose` 由原 Explorer 派发 3 个目标；验证节点没有提交任何参考 `ComputePathToPose`（本轮授权为 0）。

第二次运行的 `real_execution_summary.json`、`capture_events.jsonl`、Problem 文件、`candidate_and_goal_summary.json`、`process_cleanup.json` 和 `post_cleanup_verification.json` 均保存在仓库外运行目录。post-cleanup 验证状态为 `POST_CLEANUP_VERIFIED_NO_QUALIFIED_CASE`，`strict_c1_valid_count=3`、`range_eligible_count=0`、`selected_count=0`。`benchmark` 返回 130 是 runner 发送有界 SIGINT 后的预期退出；Explorer 与 Exporter 返回 0，容器删除回执为 PASS。

## 测试与证据

证据类型明确区分：

- `SYNTHETIC_TEST`：`python3 scripts/c3/tests/test_c4_3_single_episode_capture.py`、runner self-test；R3-T1/T2/T3 全部 PASS。
- `REAL_ROS_VERIFIED`：两次 canonical preflight、第二次正式环境的 readiness、真实候选导出、严格 C1 重载和清理证据。
- `NOT_VERIFIED`：严格地图同源、参考查询、L3、风险导出和数据集准入。

机器可读汇总：`TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_RUN_3_TEST_RESULT.json`；小型原始/派生证据索引：`TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_RUN_3_ARTIFACTS/`。大型原始证据不提交。

## 资格边界与后续

```text
SOURCE_MAP_ASSOCIATION = NOT_VERIFIED
REFERENCE_QUERY_SUBMISSION_COUNT = 0
REFERENCE_QUALIFICATION = NOT_RUN
RISK_EXPORT = NOT_RUN
DATASET_ADMISSION = NOT_GRANTED
AUTHORIZED_FORMAL_EPISODES_USED = 1
AUTHORIZED_EXPLORER_START_REQUESTS_USED = 1
```

由于唯一正式 episode 已发送 Explorer Start，不能以候选规模不合格为理由自动补采；本任务停止在这里，等待 GPT 审查并决定是否另行授权新的采样任务。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。正式运行入口、脚本、测试和配置均在算法仓库 Git 中；Docker 镜像、冻结 Explorer 部署和真实 ROS 原始目录属于已记录的外部依赖。算法工作区无未提交修改，Explorer 仓库未修改。
