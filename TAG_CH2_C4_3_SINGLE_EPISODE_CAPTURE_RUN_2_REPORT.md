# TAG_CH2-C4-3-SINGLE-EPISODE-CAPTURE-RUN-2

## 状态

`INCOMPLETE`；最终分类：`PRE_START_GATE_BLOCKED`。本轮唯一正式容器启动已经使用，之后未重试。

## 运行前门禁

R2-T1 生产部署预检 PASS：同一权威入口、Jazzy 容器、V3 参数、冻结 Explorer checkout、node-library revision fallback 与 `validate_deployment()` 全部通过；退出码 0。运行版本为 `44ae4c40a7b392de208e2439cda7c965ad888f99`，远程 `origin/main` 同 SHA。

R2-T2 PASS：离线生产选择/时间窗口/停止路径及历史 M=2 Problem 读取测试通过；严格 C1 未进入实时采集循环。

R2-T3 PASS：正式入口缺少 `episode-id/run-id` 时退出码 2；Python 编译、bash 语法及专项测试通过。

## 唯一正式运行

- Episode：`c4-3-single-episode-ep01-run2-1795693628`
- `run_id=42001`
- 外部证据目录：`/home/robot/TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_20261126_EP01_RUN2_194708`
- 正式容器启动尝试：1
- benchmark 启动：1
- Explorer 进程启动：0
- Exporter 进程启动：0
- Explorer Start 请求：0
- NavigateToPose：0
- ComputePathToPose：0

部署身份在 runner 内再次通过，但 benchmark 启动后的导航就绪稳定性检查失败：

```text
NAVIGATION_READINESS_NOT_STABLE:["CLOCK_NOT_ADVANCING"]
```

实际观察到 clock 消息曾从 `20000000` 推进到 `4090000000`，但在稳定窗口内未满足生产 `clock_progresses()` 门禁；TF 仍不可用，NavigateToPose server 未就绪。由于 Explorer 尚未启动，未发送 Start。Benchmark 进程随后以 returncode 130 清理，容器删除状态 PASS。

## 科学数据状态

`ACTUAL_CANDIDATE_BATCH_COUNT=0`、`ACTUAL_SUCCESSFUL_EXPORT_COUNT=0`、`STRICT_C1_VALID_COUNT=0`、`SELECTED_CASE_COUNT=0`。本轮未取得 Problem，不构造案例身份。

`FORMAL_EXPLORATION_EPISODES_CONSUMED=0`（Benchmark 启动但 Explorer Start 未发生）；本轮正式容器启动机会已消耗，不自动执行 EP02。

`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`REFERENCE_QUERY_SUBMISSION_COUNT=0`、`REFERENCE_QUALIFICATION=NOT_RUN`、`DATASET_ADMISSION=NOT_GRANTED`。

## 证据与交付

小型结构化证据位于 `TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_RUN_2_ARTIFACTS/`；完整 readiness、运行、清理和容器状态原件留在仓库外并在摘要中记录路径。Explorer 仓库未修改。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。
`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`（真实 EP01 被就绪门禁阻断，不扩大为正式采集 PASS）。

下一步需由 GPT 审查 clock 稳定性失败证据后决定是否授权新的 episode；本轮停止。
