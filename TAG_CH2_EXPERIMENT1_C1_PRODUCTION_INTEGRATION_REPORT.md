# TAG_CH2-EXPERIMENT1-C1-PRODUCTION-INTEGRATION-AND-REAL-CAPTURE-READINESS

任务状态：`INCOMPLETE`（离线生产接入与接口核查完成；真实采集仍被当前合同禁止，Debug adapter 全量 CTest 仍有环境/历史证据回归失败）。

## 结论

- A：`EXPERIMENT1_REAL_C1_ADAPTER_PASS`
- B：`EXPERIMENT1_K8_PRODUCTION_CHAIN_OFFLINE_PASS`
- C：`EXPERIMENT1_REAL_RUNNER_OFFLINE_READY`
- D：`EXPERIMENT1_REFERENCE_CONTEXT_COMPATIBILITY_PASS`（真实历史 M=2 Context/C3 batch 已复核；不是 K=8 真实 ROS 验证）
- E：`FIRST_BOOKSTORE_CAPTURE_STILL_BLOCKED`
- 本轮 Gazebo、ROS、Explorer、NavigateToPose、ComputePathToPose 次数均为 `0`。

采集身份已明确为“共同 Explorer 候选批次采集 + 冻结 C1 上的 Ours 离线评价”，不再把候选采集描述为 `TWO_STAGE_OURS_ONLINE`。

## 生产调用链

`run_experiment1_capture.sh` → `experiment1_real_runner.py` → `run_c4_1_c1_real_capture.py --experiment1-mode` → 现有 `tag_ch2_fixed_problem_exporter.launch.py` / `tag_ch2_fixed_problem_exporter.cpp` → JSONL 事件和严格 C1 文件 → `experiment1_c1_adapter.py` → Experiment1 selector → C2 `reference_context.py` / C3 `reference_data.py`。

适配器先调用 `validate_c1_problem.py::load_problem`，再绑定原始 capture event、runtime configuration、Problem manifest 和 M² directed relations；不会从文件夹名推断身份，也不会手写 C1 PASS。

## 历史原始 C1 核查

原始数据保留在仓库外，以下四个目录均由严格 Loader 实际加载：

| M | Problem | 配置 | 结果 |
|---:|---|---|---|
| 2 | `/home/robot/TAG_CH2_C4_3_SIMPLIFIED_PILOT_REMAINING_20261126/EP03/attempt_01/attempt/c1_export/problem_0b7702fcf09a7f4edeb4d9043cc3e0df23f7f231f84fc4e8d604024215cfdaf6` | K=4，effective K=2 | strict PASS，Experiment1 K8 gate 拒绝 |
| 5 | `/home/robot/TAG_CH2_C4_3_SIMPLIFIED_PILOT_REMAINING_20261126/EP03/attempt_01/attempt/c1_export/problem_963ca9e3e69e21cdb88f82e84986ed31123b1ed0936905fa4985d090c2e03e09` | K=4，effective K=4 | strict PASS，Experiment1 K8 gate 拒绝 |
| 6 | `/home/robot/TAG_CH2_C4_3_SIMPLIFIED_PILOT_REMAINING_20261126/EP05/attempt_01/attempt/c1_export/problem_5c89279c049f489df323e11f6dfe368da81993a2ba608c37ce936598c38e37ac` | K=4，effective K=4 | strict PASS，Experiment1 K8 gate 拒绝 |
| 7 | `/home/robot/TAG_CH2_C4_3_SIMPLIFIED_PILOT_REMAINING_20261126/EP03/attempt_01/attempt/c1_export/problem_7b66cbee59b39f104d51b062b5be10b21ac967d3fdb9f947abf642d88491a802` | K=4，effective K=4 | strict PASS，Experiment1 K8 gate 拒绝 |

四个记录均保留整数 `candidate_id`、`sorted_position`、`frontier_size` 和完整 M² relations。历史证据证明了真实格式适配，不证明 K=8 真实采集已经发生。

## Q1—Q20

| 问题 | 状态 | 实际源码位置 | 实际测试 | 证据类型 | 证据路径 | 未验证边界 |
|---|---|---|---|---|---|---|
| Q1 严格 Loader | PASS | `scripts/experiment1/experiment1_c1_adapter.py` | M=2/5/6/7 adapter test | `REAL_C1_RAW_OFFLINE` | `test_c1_production_integration.py` | 非当前 ROS 重采集 |
| Q2 格式适配 | PASS | adapter + `experiment1_capture_chain.py` | 4 个真实 Problem 进入 selector 输入 | `REAL_C1_RAW_OFFLINE` | 同上 | K8 新样本未运行 |
| Q3 ID/Frontier/Relation | PASS | adapter `candidates`/`relations` | 整数 ID、frontier_size、M² 断言 | `REAL_C1_RAW_OFFLINE` | 同上 | source-map association 仍 NOT_VERIFIED |
| Q4 Episode/Scene/Sequence | PARTIAL | adapter identity binding | event/runtime identity 断言；scene static preflight | `REAL_C1_RAW_OFFLINE` | adapter output | 历史记录 runtime scene association 明确 NOT_VERIFIED |
| Q5 复用 Exporter | PASS | existing C++ exporter/launch | entrypoint tracked + source review | `STATIC_REVIEW` | `test_c1_production_integration.py` | 未启动 ROS exporter |
| Q6 distinct batch 行为 | PASS | existing C++ batch state | `test_tag_ch2_batch_sampling` + old C4 tests | `SYNTHETIC_TEST`/`STATIC_REVIEW` | Jazzy CTest output、旧 C4 test | 未做本轮真实运行 |
| Q7 K=8 贯通 | PASS（offline） | C1 runner experiment1 branch、launch、C++ exporter | K8 command forwarding、C++ compile、batch sampling | `STATIC_REVIEW`+`SYNTHETIC_TEST` | 无 K8 Manifest 的真实 ROS 证据 |
| Q8 旧 C4 K≤4 | PASS | `run_c4_1_c1_real_capture.py::validate_args` | old C4 regression tests | `SYNTHETIC_TEST` | 未执行真实 C4 |
| Q9 每 episode 两个 distinct batch | PASS（离线逻辑） | `select_problems` | 12/12 selector tests；真实 K4 样本按配置拒绝 | `REAL_C1_RAW_OFFLINE`+`SYNTHETIC_TEST` | 未采集新 episode |
| Q10 未入选原因 | PASS | selector result manifest | `CONFIGURATION_MISMATCH` 等 reason 保留断言 | `SYNTHETIC_TEST` | 未有本轮真实 JSONL |
| Q11 Runner 生产连接 | PASS（offline） | shell、real runner、old C1 runner | delegated command/closed gate test | `STATIC_REVIEW`+`SYNTHETIC_TEST` | real execution gate closed |
| Q12 过期部署/SHA | PARTIAL | runtime identity preflight | entrypoint Git tracking、required identity fields | `STATIC_REVIEW` | 未提供现场 image/RMW/binary SHA，故 NOT_VERIFIED |
| Q13 采集与评价身份 | PASS | config fields and runner | config validation and static chain test | `STATIC_REVIEW` | 未运行 Ours 在线决策 |
| Q14 Bookstore 起点 | PASS（静态） | config `scenes.bookstore` | world/launch SHA preflight | `STATIC_REVIEW` | `BOOKSTORE_S0` 当前未重新 runtime verified |
| Q15 无 Gazebo 生命周期/Stop/Cleanup | PASS（离线门禁） | runner gate + old C4 predicates | old C4 single episode and readiness tests | `SYNTHETIC_TEST` | 本轮无真实 Start/Stop/Cleanup |
| Q16 C2 Context | PASS（历史 M2） | `reference_context.py` | controlled Context validation + adapter binding | `REAL_ROS_EVIDENCE_REVALIDATION` | 该 Context 为历史 K2，不是 K8 新 Context |
| Q17 C2/C3 K8兼容 | PARTIAL | C2/C3 read-only interfaces | existing batch revalidation 4 relations PASS | `REAL_ROS_EVIDENCE_REVALIDATION` | K8 Context/完整 K8 batch 未运行 |
| Q18 身份一致 | PASS（离线配置） | config loader and preflight | configuration ID recompute exact match | `STATIC_REVIEW` | 最终 Git commit SHA 在提交后才冻结 |
| Q19 下一次阻断 | BLOCKED（合同边界） | runtime identity/G0-G8 | no real flag accepted; scene status | `NOT_VERIFIED` | S0、现场 RMW/binaries、K8 real evidence、授权 |
| Q20 可申请授权 | NO | task gate | real flag returns exit 3 | `NOT_VERIFIED` | 不满足全部 G0-G8，不能申请本轮真实采集 |

## 测试与构建

- `python3 scripts/experiment1/test_capture_chain.py`：12/12 PASS。
- `PYTHONPATH=scripts/experiment1 python3 -m unittest -v scripts/experiment1/test_c1_production_integration.py`：4/4 PASS。
- `PYTHONPATH=scripts/experiment1 python3 -m unittest -v scripts/experiment1/test_reference_context_compatibility.py`：2/2 PASS；实际历史 Context 与 batch 均绑定到同一 M=2 C1。
- `python3 scripts/c3/tests/test_c4_3_single_episode_capture.py`：PASS；旧 C4 source gate/exporter recovery/new pilot/readiness：PASS。
- Jazzy Debug 容器构建：3 packages finished，算法 CTest 17/17 PASS，adapter 编译成功。
- 同一 adapter 全量 CTest：23/28 PASS，5 个失败已如实保留：3 个 `TagCh2FrontierBatch` 动态符号解析失败，2 个历史 `/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/...` 输入缺失。它们不改变 Python/C1 适配断言，但使本轮不能宣称全量 ROS adapter 回归完成。
- real gate：`run_experiment1_capture.sh --scene bookstore --real-execution-authorized` 返回 3，输出 `REAL_EXECUTION_NOT_ENABLED_IN_THIS_TASK`；未启动任何进程。

## 交付完整性

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮正式入口、适配器、配置、测试和报告均纳入本仓库；历史 C1/C2/C3 原始证据留在仓库外并以固定路径/身份引用。Docker 镜像和 ROS 系统库是外部依赖，身份记录于 `TAG_CH2_BUILD_ENV.md`。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`：离线强制链路已覆盖，但真实采集、现场部署身份和全量 adapter CTest 仍未满足，因此任务不能标记 COMPLETE。

下一步只能由新任务重新授权真实 Bookstore 采集；本轮到此停止。
