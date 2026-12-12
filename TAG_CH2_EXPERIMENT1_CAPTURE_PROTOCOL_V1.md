# TAG_CH2 Experiment 1 Capture Protocol V1

## 1. 适用范围

本协议定义新的 Experiment 1 Problem capture chain。它与旧 C4 选择协议并存，不替换、不修改旧 C4 记录。当前实现阶段只允许离线预检和合成测试。

## 2. 冻结输入

- Algorithm mode：`TWO_STAGE_OURS_ONLINE`；
- `M_max=12`，配置 `K=8`，每个 Problem 使用 `K_eff=min(8,M)`；
- Candidate relations 是包含 robot source `0` 的有向 M² 集合；前沿节点不允许自环，反向边不合并；
- 每 Episode 最多选择 2 个 Problem，且第二个必须来自不同 `candidate_batch_id`；
- 选择顺序仅由 `capture_sequence` 和原始输入顺序决定；
- 选择前不得读取 reference、risk、sensitivity、critical perturbation、planner result 或 first-goal flip；
- 每次记录保留 `selection_status`、`selection_reason` 和原始输入索引。

## 3. Problem 最低资格

Problem 必须同时具备：Problem/Episode/Scene/Candidate Batch/Map/Costmap/Planner 身份，`c1_validation_status=PASS`，M 个 Candidate（均有 identity 和 information gain），完整且恰为 M² 的 relation 集合，配置视距 8 和正确 `K_eff`。缺任一项不得入选。

## 4. 选择状态

允许状态：`SELECTED`、`NOT_SELECTED`、`INVALID`、`SOURCE_MISMATCH`、`DUPLICATE`。原因至少包括 `FIRST_ELIGIBLE`、`SECOND_DISTINCT_BATCH`、`SAME_CANDIDATE_BATCH`、`SELECTION_LIMIT_REACHED`、`MISSING_CAPTURE_SEQUENCE`、`DUPLICATE_PROBLEM_ID`。

## 5. 归档合同

运行归档根目录形如 `EXPERIMENT1_RUN_<RUN_ID>`，包含：

`runtime_identity/`、`deployment_manifest/`、`capture_configuration/`、`scene_evidence/`、`candidate_batches/`、`exported_problems/`、`selection/`、`stop_cleanup/`。

`capture_result.json` 必须记录配置身份、运行身份、选择状态、来源资格、论文样本资格和 Start/Action/Problem 计数。离线初始化只写 `NOT_RUN_OFFLINE_CONTRACT_ONLY` 和全零计数，不产生运行记录。

## 6. 终止与资格

真实采集若获后续独立授权，必须由新的 G0–G8 门禁、唯一运行身份、稳定 readiness、明确 Start、完整 Stop/Cleanup 和证据可读性共同决定。达到 Problem 数量不自动授予论文样本资格；reference/risk/sensitivity 结果仍需按各自协议独立生成和审查。

## 7. 当前状态

离线入口 A 通过。真实执行开关在本任务关闭；Bookstore/Corridor 真实采集均未执行。
