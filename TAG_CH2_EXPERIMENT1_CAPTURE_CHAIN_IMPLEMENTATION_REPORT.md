# TAG_CH2 Experiment 1：Capture Chain 离线实现报告

任务：`TAG_CH2-EXPERIMENT1-CAPTURE-CHAIN-OFFLINE-IMPLEMENTATION`

状态：`INCOMPLETE（离线采集入口实现完成；完整 C2/C3 生产批处理和真实 Bookstore 采集未验证）`

本轮只实现并验证独立的 Experiment 1 离线采集链。没有启动 Gazebo、ROS、Explorer、Nav2 Action 或 ComputePathToPose；没有产生正式 Episode/Problem。计数为：`Gazebo=0`、`Explorer Start=0`、`NavigateToPose=0`、`ComputePathToPose=0`、`formal episode=0`、`new formal Problem=0`。

## 1. 实现范围

新增 `scripts/experiment1/` 独立入口，包含：

- V1 JSON 配置，固定 `M<=12`、`K=8`、`H_eff=min(8,M)` 和有向 `M²` 关系；
- `experiment1_capture_chain.py`：配置校验、Problem 身份/C1 结构校验、离线场景预检、C2 Context 身份绑定和归档合同初始化；
- `experiment1_problem_selector.py`：独立重导出入口；
- `run_experiment1_capture.sh`：离线预检入口；任何 `--real-execution-authorized` 请求在本任务中明确拒绝；
- `test_capture_chain.py`：12 项专项测试。

选择器只按实际 `capture_sequence` 排序，最多选择两个不同 `candidate_batch_id` 的合格 Problem。它不读取 reference、risk、sensitivity、critical perturbation、first-goal flip 或 planner result 字段，并保留每条记录及未选原因。

旧 `scripts/c4/c4_3_selection_protocol.py`、C1/C4 历史协议和 Ours 生产算法未修改。

## 2. 配置与身份

| 项目 | 值 |
|---|---|
| 配置 | `scripts/experiment1/config/experiment1_capture_v1.json` |
| configuration_id | `74f5fa4b6a6e19eb210c582e023d5a44ab5ac5170d006ea247681709f4528b77` |
| Algorithm source（实现提交） | `c0d92ef51423a1eafa5d68d97836aacf05f26a08` |
| Explorer source | `11bf6c2a542d05c924d1902e1e72588f9932ece2` |
| 模式 | `TWO_STAGE_OURS_ONLINE` |
| 最大候选/配置视距 | `M=12` / `K=8` |
| 选择上限 | 每 Episode 2 个独立 Candidate Batch Problem |
| 真实执行 | 本任务关闭；显式真实标志返回 `REAL_EXECUTION_NOT_ENABLED_IN_THIS_TASK` |

配置中的 Algorithm SHA 绑定本轮实现提交 `c0d92ef51423a1eafa5d68d97836aacf05f26a08`，configuration_id 已按去除自身字段后的规范 JSON 重新计算。

## 3. 验收矩阵

| requirement_id | 生产入口/实现位置 | 实际测试与断言 | 证据范围 | 状态 |
|---|---|---|---|---|
| E1-CFG | `load_config/validate_config` | 配置哈希自洽、M/K/选择上限及禁止结果依赖 | `SYNTHETIC_TEST` | PASS |
| E1-K8 | `effective_horizon/validate_problem_record` | M=2,3,4,5,6,7,8,12 均满足 `min(8,M)`；非法 M/H 拒绝 | `SYNTHETIC_TEST` | PASS |
| E1-M2 | `expected_edges/validate_problem_record` | 反向边保留、无前沿自环、数量严格 M² | `SYNTHETIC_TEST` | PASS |
| E1-SELECT | `select_problems` | 0/1/2/3 输入、顺序、重复批次、重复 ID、无效记录及理由 | `SYNTHETIC_TEST` | PASS |
| E1-INDEPENDENCE | `select_problems` | 修改结果字段后选择输出完全一致 | `SYNTHETIC_TEST` | PASS |
| E1-IDENTITY | `validate_problem_record` | 缺 Candidate identity/information gain、Costmap identity 错误、scene identity 缺失拒绝 | `SYNTHETIC_TEST` | PASS |
| E1-ARCHIVE | `initialize_archive` | 目录、`capture_result.json`、所有运行计数为零 | `SYNTHETIC_TEST` | PASS |
| E1-C2 | `validate_reference_context_binding` | 完整绑定通过，Costmap mismatch 拒绝，未提交查询 | `SYNTHETIC_TEST` | PASS |
| E1-RUNNER | `run_experiment1_capture.sh` | `bash -n`、离线入口和真实标志拒绝 | `SYNTHETIC_TEST` | PASS |
| E1-SCENE-B | `scene_preflight` | Bookstore 世界/launch 文件及 SHA 通过；起点仍标历史未现场验证 | `STATIC_REVIEW` + `SYNTHETIC_TEST` | PASS（静态范围） |
| E1-SCENE-C | `scene_preflight` | Corridor 世界/launch 文件通过，但起点身份缺失被保留为 PARTIAL | `STATIC_REVIEW` + `SYNTHETIC_TEST` | PARTIAL |
| E1-REAL | Runner real gate | 本轮真实执行关闭，未产生 ROS 证据 | `NOT_VERIFIED` | NOT_RUN |

## 4. Q1–Q20

| 问题 | 结论 | 代码/测试/证据 | 未验证边界 |
|---|---|---|---|
| Q1 是否为独立入口 | 是 | `scripts/experiment1/run_experiment1_capture.sh`、12 项专项测试 | 未做真实启动 |
| Q2 K=8 是否支持 M=2..12 | 是，离线结构支持 | `test_configuration_and_horizon_m2_to_m12` | 未验证真实 C1 导出 |
| Q3 是否使用 `min(8,M)` | 是 | `effective_horizon` 及 Problem 校验 | 无 |
| Q4 是否保留 M² directed relations | 是 | `expected_edges`、反向边/无自环断言 | 未验证在线导出器调用 |
| Q5 是否最多选两个 Problem | 是 | 选择上限配置及 3-record 断言 | 未验证真实 Episode 时间序列 |
| Q6 是否必须不同 Candidate Batch | 是 | `SAME_CANDIDATE_BATCH` 反例 | 无 |
| Q7 是否按 capture order | 是 | 序列重排测试和 `selection_input_index` | 未验证真实事件源字段 |
| Q8 是否依赖 reference/risk/sensitivity | 否 | 结果字段扰动后输出相同 | 无 |
| Q9 是否保留未选及原因 | 是 | invalid/duplicate/limit/batch 原因断言 | 未做真实归档回读 |
| Q10 是否保留 C1/身份资格 | 是 | identity、candidate、M²、K、C1 PASS 校验 | 未验证生产 C1 进程联接 |
| Q11 是否独立于旧 C4 | 是 | 新目录/入口；旧 C4 文件未修改 | Git 最终审查待提交时完成 |
| Q12 是否支持 C2 Context 绑定 | 是，离线适配器通过 | `validate_reference_context_binding` 及 mismatch 反例 | 未调用完整 C3 batch runner |
| Q13 是否提交 ComputePath | 否 | 离线入口固定计数 0 | 真实参考查询未授权 |
| Q14 Bookstore 静态预检 | PASS | 世界/通用 launch 文件及 SHA 匹配 | 当前 S0 不是现场运行验证 |
| Q15 Corridor 静态预检 | PARTIAL | 世界/launch 匹配；`CORRIDOR_START_NOT_VERIFIED` | 起点、候选分布和真实启动未验证 |
| Q16 是否真实采集 | 否 | real gate 明确拒绝；所有计数 0 | 需后续独立合同 |
| Q17 归档格式是否冻结 | 是 | 8 个目录和 `capture_result.json` 初始化测试 | 未有真实原始文件 |
| Q18 是否授予论文样本资格 | 否 | `thesis_sample_admission=NOT_GRANTED` | 需真实证据和完整参考链 |
| Q19 是否可直接启动下一轮 | 否 | 本任务 real execution disabled；Bookstore start 仍历史未验证 | 需用户新授权 |
| Q20 最小下一步 | 独立审查后再决定一次 Bookstore 短采集 | 见 `TAG_CH2_EXPERIMENT1_FIRST_BOOKSTORE_REAL_CAPTURE_CONTRACT.md` | 不自动执行 |

## 5. 测试与证据

实际命令和结果见 `TAG_CH2_EXPERIMENT1_CAPTURE_CHAIN_TEST_EVIDENCE.md` 及 `TAG_CH2_EXPERIMENT1_CAPTURE_CHAIN_TEST_RESULT.json`。当前结果为：新专项 `12/12 PASS`，历史审计回归 `3/3 PASS`，Shell/Python 语法检查 PASS，Bookstore 离线预检 PASS，Corridor 离线预检 PARTIAL。

证据分类：专项测试为 `SYNTHETIC_TEST`，文件身份为 `STATIC_REVIEW`；没有 `REAL_ROS_VERIFIED`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（以本轮明确暂存并提交全部新增正式脚本、配置、测试和报告为前提）。外部世界文件、ROS/Docker 环境和大型原始日志不复制入仓库，配置记录其路径和 SHA；本轮没有仓库外自编写正式运行依赖。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`：本报告只对已执行的离线行为作 PASS 声明，Corridor 起点、完整 C2/C3 batch、真实 ROS 和论文样本资格均未被升级。总体仍为 `INCOMPLETE`，因为这些边界是本任务明确禁止或尚未验证的后续条件。

## 6. 结论

- A：`EXPERIMENT1_CAPTURE_ENTRY_OFFLINE_PASS`。
- B：`EXPERIMENT1_REFERENCE_CHAIN_NOT_VERIFIED`（身份绑定适配器 PASS；完整 C2/C3 生产批处理未执行）。
- C：`FIRST_BOOKSTORE_CAPTURE_STILL_BLOCKED`（本任务禁止真实运行，且当前 Bookstore S0 仅有历史身份，未完成当前部署/readiness 认证）。

本轮完成 Git 交付后停止，不自动进行真实 Bookstore capture、正式论文实验或下一轮任务。
