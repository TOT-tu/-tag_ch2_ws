# TAG_CH2-ROS-RUNTIME-KNOWLEDGE-CONSOLIDATION

## 结果

`COMPLETE`：从 RUN-3 Attempt 02 原始证据和实际版本化入口提取当前成功基准，建立真实 ROS 运行指南，并在双仓 `AGENTS.md` 与共享 Skill 中加入任务开始及交付阶段的复用约束。本任务只执行静态读取、文档修改与 Git 交付；没有启动 Docker、ROS、Gazebo、Nav2 或 Explorer。

## 成功基准核查

- runtime algorithm SHA：`79e7192fd2814a503a013712c88b20d9431eafdc`
- evidence delivery SHA：`99be6ceef800933e7e9ecb8b74b7417925deb106`
- 原始证据：`/home/robot/TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_20261126_EP01_RUN3_ATTEMPT_02_200650`
- canonical launcher：`scripts/c4/run_c4_3_single_episode_capture.sh`
- production runner：`scripts/c3/run_c4_1_c1_real_capture.py`
- post-cleanup verifier：`scripts/c4/verify_single_episode_capture.py`
- runtime guide SHA-256：`bd6883cc9e68fe8e859bb828fda8f345a5fef54b34c785bf91416068b008d653`

完整外层命令由版本化 launcher 与实际参数重建，标记 `RECONSTRUCTED_FROM_VERSIONED_LAUNCHER`。容器内展开命令、环境、挂载和 runtime 来自保存的 `container_state.json`。实际 readiness 为 PASS；Explorer Start 一次，Explorer 派发 3 个 NavigateToPose 目标；导出 3 个 strict C1-valid Problem；Stop、进程和容器清理通过；无参考查询。最终 M=1、5、7 均不在 2—4 范围，未授予案例资格。

## 修改摘要

- 新增 `TAG_CH2_ROS_RUNTIME_GUIDE.md`：权威入口、成功 Docker/部署身份、Shell 与启动顺序、历史故障表、有界恢复和证据边界。
- 算法仓库 `AGENTS.md`：真实任务开始时强制读取指南和已验证入口。
- Explorer 仓库 `AGENTS.md`：引用算法仓库指南，同时明确文档 HEAD 不改变冻结部署身份。
- `.agents/skills/tag-ch2-delivery/SKILL.md`：新增 `TAG_CH2_ROS_RUNTIME_POLICY_V1`，用于运行规范复用和交付核查，不扩大授权。
- `TAG_CH2_OPEN_ISSUES.md`：仅追加规范固化记录和仍未解决边界。

## 验收映射

| requirement_id | production/evidence entry | 实际检查 | evidence scope | 状态 |
|---|---|---|---|---|
| RK-A | RUN-3 Attempt 02 原始目录、三个版本化入口 | 核对 container config、readiness、Explorer、Exporter、Stop、cleanup 和 post verification | `STATIC_REVIEW` of prior `REAL_ROS_VERIFIED` evidence | PASS |
| RK-B | `TAG_CH2_ROS_RUNTIME_GUIDE.md` | 六部分齐全；未验证字段明确标注 | `STATIC_REVIEW` | PASS |
| RK-C | 双仓 `AGENTS.md` | 均含任务开始时读取与授权边界 | `STATIC_REVIEW` | PASS |
| RK-D | shared Skill | 新旧三个策略标记保留；不扩大触发权限 | `STATIC_REVIEW` | PASS |
| RK-E | realpath、SHA-256、marker 和 diff 检查 | source/active 同一文件；运行时自动重载不可证明 | `STATIC_REVIEW` | PASS |
| RK-GIT | 双仓显式暂存、普通提交与推送 | 不含生产源码、日志或构建产物 | `STATIC_REVIEW` | PASS |

## 未验证字段与边界

- `QT_QPA_PLATFORM` 未出现在保存的 Docker `Config.Env` 中，但进程级有效值没有独立记录：`NOT_VERIFIED`。
- 实际 GPU 加速：`NOT_VERIFIED`；保存的容器为 `runc`，无 DeviceRequests。
- 容器有效 UID/GID：`NOT_VERIFIED`；`Config.User` 为空。
- preflight 与正式模式全部参数一致性、地图/Costmap 完整新鲜度及严格同源、最终科研案例自动资格仍未解决。
- `SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`，`DATASET_ADMISSION=NOT_GRANTED`。

## 交付自审

```text
PRODUCTION_SOURCE_CHANGED = NO
DOCKER_CONTAINER_START_COUNT = 0
BENCHMARK_START_COUNT = 0
GAZEBO_START_COUNT = 0
EXPLORER_START_REQUEST_COUNT = 0
REFERENCE_QUERY_SUBMISSION_COUNT = 0
ACCEPTANCE_EVIDENCE_INTEGRITY = PASS
RUNTIME_DEPENDENCY_GIT_COVERAGE = PASS
```

本任务为规范文档任务，不执行 ROS 构建、CTest 或仿真。所有新增/修改正式文档与规范均纳入对应仓库；历史大型原始证据继续保留仓库外并在指南中记录位置。

## Skill 有效版本

最终 SHA-256 与双仓提交 SHA 在提交后核对并填入本节：

```text
SKILL_SOURCE_PATH = /home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md
SKILL_SOURCE_SHA256 = d179de96d4fe7b3d89186d6b63c014eb2b0a0b833328f9742dbf3bbeb136b40b
SKILL_ACTIVE_PATH = /home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md
SKILL_ACTIVE_SHA256 = d179de96d4fe7b3d89186d6b63c014eb2b0a0b833328f9742dbf3bbeb136b40b
SKILL_POLICY_MARKER_FOUND = true
SKILL_CONTENT_MATCH = true
SKILL_RUNTIME_ACTIVATION = UNVERIFIED
```

运行时自动重新加载无法由磁盘内容一致性证明；下一真实任务开始时仍须显式读取 active Skill 和运行指南。
