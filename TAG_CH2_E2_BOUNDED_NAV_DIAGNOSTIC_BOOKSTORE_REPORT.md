# TAG_CH2-E2-BOUNDED-NAV-DIAGNOSTIC-BOOKSTORE

状态：`COMPLETE_PENDING_GPT_REVIEW`

本轮仅执行一次诊断性 Bookstore 运行；未执行正式科研 episode、TAG_CH2 `ComputePathToPose` 或后续实验。

## 身份与门禁

- Algorithm 运行源码：`80126ae0fced0f34390d799b1449b7823fe88a2d`
- Explorer 冻结源码：`87e32da84764c55a178aee89950564b0849d0463`
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- Manifest：`/home/robot/TAG_CH2_E2_BOUNDED_NAV_DIAGNOSTIC_BOOKSTORE_20261206/deployment_manifest.json`，SHA-256 `2363fa629be5758682acafc06bf3493965c21d2c828d42d6c6f70e912e2e7afe`
- 诊断配置：`scripts/e2/config/original_mrtsp_nav_diagnostic.yaml`，SHA-256 `0b73c4d7e73313fd7eb057d3a5bb86058a968dfc489380257939a909eb548cdd`
- 配置硬上限：`tag_ch2_max_navigate_submissions=8`；Manifest 校验和完整无仿真 Preflight 均 PASS。
- X11/G0 检查 PASS；容器内 GLX 可用（Mesa llvmpipe）；未切换渲染模式。

## 验收矩阵

| 项目 | 实际命令/证据 | 结果 |
|---|---|---|
| T1 D0/部署身份 | Jazzy DDS 生产测试；Manifest 与源码身份核验 | PASS |
| T2 硬预算 | Explorer `dispatchGoalRequest()` 源码门禁、E1 转发测试、实际提交计数 | PASS，8/8，未发生第9次提交 |
| T3 动态采集 | `nav_diagnostic/observer_status.json` 及三通道 JSONL | PASS |
| T4 事件诊断 | 8 个 Goal UUID 的 Status/Feedback、odom、clock、日志 | PASS |
| T5 G8/证据 | Stop/idle、Observer flush、进程组清理、容器退出 | PASS |

## 实际运行

- Bookstore 启动：1；Explorer Start：1；NavigateToPose：8；TAG_CH2 主动规划查询：0；正式 episode：0。
- Goal 终态：7 个 `SUCCEEDED`，最后一个 `CANCELED`（Stop 时有界取消）。
- 运行仿真时钟约 `26.82 s → 179.39 s`；Observer 状态 `PASS`，`flush_complete=true`、`shutdown_observed=true`、`dropped_count=0`、`truncated=false`。
- 记录数：`/cmd_vel_nav` 1477、`/cmd_vel_smoothed` 1910、`/cmd_vel` 833、odom 1272、clock 306、Navigate status 80、feedback 1148；三速度通道均有非零线速度样本。
- 运行属于 `DIAGNOSTIC_ONLY` / `NOT_ADMITTED`，因此 E2 指标整理器报告 `NOT_ADMITTED` 不构成正式科研资格或本轮失败；外层退出码为2，原因是正式 return-boundary 指标不适用于诊断模式。原始证据已保留。

## 结论

本轮成功取得真实三通道速度、Odometry、Clock、Goal 状态/反馈和清理证据。未出现可据此宣称 P01 停滞物理根因的唯一证据；详见 `TAG_CH2_BOUNDED_NAV_CAUSAL_DIAGNOSIS.md`。本轮不自动进入三模式 Pilot。

证据根目录：`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/bounded_nav_diagnostic_bookstore_20261206/`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（本轮使用的脚本、诊断配置及测试已在 Algorithm Git；镜像、ROS系统和大型原始日志按规范留在仓库外并记录身份）。
