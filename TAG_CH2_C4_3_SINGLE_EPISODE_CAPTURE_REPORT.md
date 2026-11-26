# TAG_CH2-C4-3-SINGLE-EPISODE-CAPTURE

## 状态

`INCOMPLETE`；科学运行分类为 `PRE_START_GATE_BLOCKED`。本轮唯一授权的容器启动在 benchmark/Explorer 启动前因外层 shell 的未绑定变量错误退出，按合同不自动重启。

## SE-A 离线准备

- 修正 `TAG_CH2_C4_3_SIMPLIFIED_HISTORICAL_CASE_INVENTORY.csv` 中 XR 三条记录的 Manifest SHA，并依据原始 `problem_manifest.json` 重新计算；三个 Problem 的 `session_id` 和 `batch_id=1` 均由 `capture_events.jsonl` 核对。
- `scripts/c3/run_c4_1_c1_real_capture.py` 增加 `--simplified-pilot`、`--min-selected-candidates`、`--max-selected-candidates`，生产选择范围为 2≤M≤4；简化模式要求 Exporter 事件同时提供 `0 <= freeze_elapsed_since_capture_start <= export_completed_elapsed_since_capture_start <= 90`。
- 有效采集窗口结束时间改为实际立即 Stop 请求时间，不包含停止后的严格验证和清理。
- 新增 `scripts/c3/tests/test_c4_3_single_episode_capture.py`，通过现有严格 C1 Problem 和生产 `inspect_problem`/`final_capture_status` 路径验证 SE-T1/T2。

## SE-A/SE-T3 结果

| 项目 | 结果 | 证据 |
|---|---|---|
| SE-T1 候选范围 | PASS | `python3 scripts/c3/tests/test_c4_3_single_episode_capture.py` |
| SE-T2 数量/窗口/安全资格 | PASS | 同上；生产判定函数实际断言 |
| SE-T3 部署身份 | PASS | `TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_ARTIFACTS/deployment_identity.json` |
| Python 编译及既有 runner self-test | PASS | `python3 -m py_compile ...`; `run_c4_1_c1_real_capture.py --self-test` |

## SE-B 唯一真实启动尝试

运行目录：`/home/robot/TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_20261126_EP01_184321`（大型原始日志留在仓库外）。

实际运行使用 Jazzy 镜像 `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，算法提交 `87736c9e6eacebd3e6481083320256b175f22ec0`，冻结 Explorer revision `37db975e0ec26cba504a194b0d5dad2a22d6d012`，独立 ROS domain `213`，run_id `41261`。

容器在执行 `source /opt/ros/jazzy/setup.bash` 时退出：

```text
/opt/ros/jazzy/setup.bash: line 8: AMENT_TRACE_SETUP_FILES: unbound variable
```

这是本次 runner 外层 `set -u` 导致的 PRE-START 启动门禁错误；没有启动 benchmark、Explorer 或 Exporter，没有发送 Explorer Start，也没有执行任何 Nav2 Action。根据任务合同，`AUTHORIZED_RECOVERY_RESTARTS=0`，不重试。

## 科学数据状态

`ACTUAL_CANDIDATE_BATCH_COUNT=0`、`ACTUAL_SUCCESSFUL_EXPORT_COUNT=0`、`STRICT_C1_VALID_COUNT=0`、`SELECTED_CASE_COUNT=0`。未取得正式 Problem，不能标记 `PRE_QUERY_SELECTED_PILOT_CASE`。

`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`REFERENCE_QUERY_SUBMISSION_COUNT=0`、`REFERENCE_QUALIFICATION=NOT_RUN`、`RISK_EXPORT=NOT_RUN`、`DATASET_ADMISSION=NOT_GRANTED`。

## 交付与范围

本轮没有修改 Explorer 仓库、生产 C++、D0-EVAL、参考查询、L3 或风险逻辑。只提交简化采集 Python、专项测试、历史清单修正、阶段报告和小型身份/失败摘要；完整运行目录、地图和构建产物留在仓库外。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。正式入口和本轮新增测试均已纳入算法仓库 Git；Docker、ROS、冻结部署和真实运行原始目录按 Skill 规则作为已记录外部依赖保留。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS` 对已执行的离线门禁；真实 episode 验收为 `BLOCKED`，不扩大为数据采集 PASS。

推荐下一步：在新的授权任务中修正容器 wrapper 的 `set -u`/ROS setup 处理后，重新进行一次新的 episode；本轮不自动重试。
