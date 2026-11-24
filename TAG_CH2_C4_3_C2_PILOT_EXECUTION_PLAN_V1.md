# TAG_CH2 C4-3-C2 Pilot Execution Plan V1

本文件是下一阶段真实执行计划，不构成当前 C4-3-C1 的运行授权。C4-3-C1 期间 `REAL_PILOT_EPISODE_COUNT=0`、真实 ROS 环境启动数为 0、Action 提交数为 0。

## 两段式流程

第一段按冻结协议顺序执行 `PILOT-01` 至 `PILOT-09`，每个 slot 使用独立 bookstore episode。每个 episode 最多 90 s、3 个导出 Problem、3 个 `NavigateToPose` 目标和 1 个入选 Problem。实际数量是上限而非保证；所有尝试、失败、未导出和未入选记录均保留。严格 C1、实际事件顺序、capture metadata、配置身份和目标 M 均通过后，选择实际采集顺序中的首个 `SELECTED_PRE_QUERY`，随后原子冻结 `capture_attempts.json`、`capture_records.csv` 和 `selection_result.json`。

第二段只对已冻结的入选案例执行 M² 参考查询和 A/B 风险证据获取。全部九个 slot 均有合格案例时的理论关系上界为 `3*(2²+3²+4²)=87`，不代表当前授权的 Action 数量。每个实际案例的 M² 关系从严格 C1 关系集合推导，不接受调用方填写的数量。可信 `NO_VALID_PATH`、参考资格失败或风险资格不足均保留原事实，不替换 Problem、不补采 episode、不以启发式代价补全。

## 身份与门禁

必须绑定 `selection_protocol_id=aee7705019f76e21ce16aefc3c187412ef829f8dac6bae7a04c1b6fe5a798716` 及 `TAG_CH2_C4_3_PILOT_CAPTURE_CONFIGURATION_V2.json` 的 `capture_configuration_id=83106101bf27b87191dee86a2f753ed888a3e841874131780193b5aeca00b5c3`、slot、episode、Exporter 事件行序、Problem ID、Problem manifest SHA 和实际来源。生产采集入口必须从 V2 配置生成采集器参数并保存实际有效参数；任何不一致均不得入选。

参考入口 `scripts/c4/run_c4_3_pilot_reference_batch.sh` 在 ROS 初始化前检查整个冻结目录、manifest 摘要、协议/配置身份、精确 slot/Problem、严格 C1 及真实执行授权。通过后只调用现有 `scripts/c3/c3_c3_full_m2_action.py`、`C3BatchCoordinator` 和 `C3RealControlledQueryRunner`，再依次进行正式 Batch 验证、独立代价、L3 与 A/B 风险资格；不创建第二套 Action 生命周期。可信 `NO_VALID_PATH` 或不完整 Batch 只能保留诊断事实，不授予完整有限参考资格。

## 安全边界

全部查询和风险导出完成后才进入 C4-3-D。真实运行保留立即 Stop、逐边 H0 恢复、Action 终态和容器实际删除证据。`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、严格地图同源、跨冻结在线能力和论文性能结论不因本计划自动改变。

## C4-3-C2-A：九 slot 采集与整体冻结

### 2026-11-24 execution record

The PA-1/PA-2 offline gates passed and the frozen source was deployed. `PILOT-01` was started in an isolated fixed-image container, but the pre-start gate timed out at `planner ACTIVE and raw Costmap`; no Explorer Start, candidate export, or reference query occurred. Per the safety-stop rule, `PILOT-02` through `PILOT-09` were recorded as `NOT_RUN`. No selected problem was published and C4-3-C2-B remains unauthorized. See `TAG_CH2_C4_3_C2_A_PILOT_CAPTURE_AND_FREEZE_REPORT.md`.

RUN-1 used the historically verified bridge/SHM/X11 deployment settings and completed all nine slots. Each slot recorded one Start and a confirmed Stop, but all nine ended `NO_ELIGIBLE_CAPTURE` with zero formal Problem exports. No selected problem was published; C4-3-C2-B remains unauthorized.

The subsequent exporter-recovery engineering episode verified the explicit capture-window start and normal deadline classification, but produced zero candidate batches and zero Problems. It is engineering evidence only, not a formal pilot slot. Recommended next stage is `D0-EVAL-OFFLINE-STRATEGY-EVALUATOR`; new pilot capture remains gated on resolving candidate publication/Explorer navigation availability.

每个 slot 在明确的真实授权下调用 `scripts/c4/c4_3_pilot_capture.py --real --real-execution-authorized`，并传入协议、V2 配置、slot、预登记 episode ID、全新 attempt root，以及以 `scripts/c3/run_c4_1_c1_real_capture.py` 开头的完整 runner command（含实际 Explorer/Control 二进制、参数文件、validator、run ID）。入口在进程启动前写入 episode registration，并从 V2 自动追加目标 M、K、90 秒/3 Problem/3 Navigate 限制和身份参数。

按 `PILOT-01` 至 `PILOT-09` 顺序完成或发生安全阻断后，汇总所有实际 attempt 和 Exporter 事件；调用同一模块的 `build_records()` 与 `freeze_records(..., evidence_type="REAL_ROS_EVIDENCE")` 一次性发布整个选择目录。安全阻断停止后续执行；普通 `NO_ELIGIBLE_CAPTURE` 记录后按计划进入下一 slot。不得在参考结果可见后补采或改变选择。

## C4-3-C2-B：冻结选择后的参考与风险资格

对每个精确 `SELECTED_PRE_QUERY` 调用 `scripts/c4/run_c4_3_pilot_reference_batch.sh --execute`，传入冻结目录、V2 配置、manifest SHA、slot、Problem ID、Problem 目录、全新输出目录及 `c3_c3_full_m2_action.py` 的完整 Probe/双仓/镜像参数。Shell 只转交既有正式 C3 Action 生命周期；后续由 `scripts/c4/c4_3_pilot_pipeline.py::run_pipeline` 按正式 Batch 验证、独立代价、候选矩阵、L3、风险导出和风险验证的条件顺序执行。每个入选 Problem 最多一个 Batch，真实 Action 上限须由 C4-3-C2 指令另行授权。
