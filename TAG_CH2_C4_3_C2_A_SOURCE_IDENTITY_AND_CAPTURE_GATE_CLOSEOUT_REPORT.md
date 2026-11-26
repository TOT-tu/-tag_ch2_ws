# TAG_CH2-C4-3-C2-A-SOURCE-IDENTITY-AND-CAPTURE-GATE-CLOSEOUT

## 状态

`COMPLETE（离线来源身份与采集门禁修复已完成，等待 GPT 审查）`

本阶段没有重新启动 Gazebo、bookstore、Explorer Start，也没有发送任何 Nav2 Action。正式 Pilot 和数据集资格仍为 `NOT_VERIFIED` / `NOT_GRANTED`。

## 根因与修复

NP3 的 27 个候选批次全部被拒绝并非 allow-list 过严：Explorer 是从不含 `.git` 的 symlink 源码路径构建，CMake 的 `git rev-parse` 无法取得身份，运行时嵌入 `source_revision='UNKNOWN'`。NP3 `capture_summary.json` 同时记录 `source_revision is malformed or not in the audited revision allow-list`。原始 NP3 证据未修改。

本轮修复：

1. `validate_deployment()` 和真实采集入口核查 checkout、构建源身份及实际 Explorer node library 嵌入的 revision；任一不匹配即失败关闭。
2. 候选回调在最早安全点检查 `message.source_revision`，不匹配立即终止本次采集；Exporter 异常退出也分类为安全阻断。
3. 正式入口禁止 safety failure 后继续 slot；只保留非安全失败记录。
4. `CandidateBatchSamplingState` 提取为生产 C++ 状态组件；`DISTINCT_CANDIDATE_BATCH_FIRST_SUCCESS` 与原 `LEGACY_SNAPSHOT_BASED` 均保留并有 CTest 覆盖。
5. 冻结验证器从磁盘重新加载并重建来源选择结果，检查 slot 集合、重复 slot、REAL/SYNTHETIC 证据边界及来源记录一致性。

## 部署身份与冷启动预检

使用镜像 `autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。Explorer checkout SHA 与审计 revision 均为 `37db975e0ec26cba504a194b0d5dad2a22d6d012`。构建时复制包含 `.git` 的 checkout 到容器独立工作区；node library 中实际包含该 revision。

- Explorer executable SHA-256: `10dd0725df160bcb58cf8adfb5ad3f18d413f37a4a8c3d013e69a2124ccda3c4`
- Explorer node library SHA-256: `60c8129c194b061f5b25c01f9ce641b6b5634f5a7f20cf666be2abe5838b34a6`
- Exporter executable SHA-256: `957142c9daffc70721813408180259bc0cce5d81761c5aef4d3f2879c0ae7fd1`
- Installed exporter launch SHA-256: `53727974a7370b86ba8054729c83e38cec79a3f8c99a5c0bd7095a83dbf2e29a`
- 冷启动日志 SHA-256: `cefe4126427e18fcc4d72a4bdeddbfe2e934b7eec5e7a5986221634729181d71`

冷启动使用 `autostart=false`、未调用 Explorer Start；实际日志观察到 `source_revision='37db975e0ec26cba504a194b0d5dad2a22d6d012'`。部署身份结构化证据见 `.../deployment_identity.json` 与 `deployment_preflight.json`。

## 专项测试矩阵

| 测试 | 实际命令/证据 | 结果 |
|---|---|---|
| SC-T1 | `python3 scripts/c4/tests/test_c4_3_c2_a_source_identity_gate.py`; node library 嵌入 revision 与错误 revision 拒绝 | PASS |
| SC-T2 | 同上；`orchestrate_slots` 首个安全失败后仅调用 PILOT-01，后续 NOT_RUN；来源错误/Exporter 异常均安全阻断 | PASS |
| SC-T3 | 同上；编译并执行生产 `CandidateBatchSamplingState`，另有 `test_tag_ch2_batch_sampling` | PASS |
| SC-T4 | 同上；生产 records/freeze/selection 路径生成 1 条非空 synthetic 选择并独立验证 | PASS |
| SC-T5 | 同上；篡改磁盘来源记录后重新加载验证并拒绝 | PASS |
| NP-T1..NP-T5 | `python3 scripts/c4/tests/test_c4_3_c2_a_new_pilot_capture.py` | PASS |
| ER-T1..ER-T4 | `python3 scripts/c4/tests/test_c4_3_c2_a_exporter_recovery.py` | PASS |
| PA-T1..PA-T5 | `python3 scripts/c4/tests/test_c4_3_c2_a_pilot.py` | PASS |
| ROS adapter CTest | Jazzy Docker 独立 Debug workspace: `ctest --test-dir /tmp/source_gate_rebuild/build/tag_ch2_ros_adapter --output-on-failure` | 22/22 PASS |
| Python syntax | `python3 -m py_compile scripts/c3/run_c4_1_c1_real_capture.py scripts/c4/*.py` | PASS |

CTest 的 22 项包括新增生产采样状态测试；构建配置为 `Debug`、`BUILD_TESTING=ON`、`CMAKE_EXPORT_COMPILE_COMMANDS=ON`，运行于规定 Jazzy 镜像。未执行真实 ROS 查询，因此真实能力标记 `NOT_VERIFIED`。

## 非空选择与证据边界

SC-T4 使用历史真实 C1 Problem 作为只读 payload，但本轮生成的选择四文件明确标记 `SYNTHETIC_TEST_ONLY`，记录数 1、选择数 1；不能作为正式 Pilot 数据集。文件位于：

`TAG_CH2_C4_3_C2_A_SOURCE_IDENTITY_AND_CAPTURE_GATE_CLOSEOUT_ARTIFACTS/synthetic_nonempty_selection/`

NP3 原始诊断、冷启动部署身份、测试输出及 SHA-256 inventory 位于同一证据目录。NP3 原始日志仍在仓库外，报告仅提交必要摘录和原件路径，不改写历史证据。

## Git 完整性

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口为 `scripts/c3/run_c4_1_c1_real_capture.py`、`scripts/c4/c4_3_configuration.py`、`scripts/c4/c4_3_run_pilot_capture.py`、`scripts/c4/c4_3_validate_pilot_freeze.py`、`src/tag_ch2_ros_adapter/src/tag_ch2_fixed_problem_exporter.cpp`、对应 launch、生产采样头文件、CTest 及 `test_c4_3_c2_a_source_identity_gate.py`。这些项目自有文件和本报告/小型证据均纳入本次 Git 提交；Docker、ROS 系统库、真实地图、原始运行日志和构建产物留在仓库外并记录身份及复现条件。

## 尚未解决及下一步边界

真实正式 Pilot 尚未重跑，正式 `REAL_ROS_EVIDENCE` 选择仍为空，数据集 admission 未授予，严格地图同源问题仍由 OI-01/OI-02 跟踪。本阶段完成后停止，不自动进入 C4-3-C2-B。
