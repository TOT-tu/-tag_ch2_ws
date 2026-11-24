# TAG_CH2-C4-1-C2-VERIFY-2-FULL-M3

状态：`COMPLETE`（本阶段已完成一次受控 M=3 运行、证据整理和安全收尾；结果分类为 `FULL_M3_EXECUTION_BLOCKED`，等待 GPT 审查）

## 1. 执行范围与身份

- 算法源码冻结：`6ca9ca7d112a862741803936f93a118600f948dc`（本次真实运行实际使用）
- 交付源码 HEAD：`67ccb8e`（仅包含离线 Graph 验证器修正、摘要勘误和本阶段报告；真实运行证据不声称由该后续 HEAD 产生）
- Explorer：`37db975e0ec26cba504a194b0d5dad2a22d6d012`
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 SHA：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- ROS：Jazzy；Debug；编译数据库中未定义 `NDEBUG`
- 被动 Probe SHA：`6f9c7f1943dbaf4edc8320c27192086d0086d005f6cb43211eb19a6834983645`
- 受控 Probe SHA：`4ea46abe7cdfe2b7d8fedd77c34fdcadfc920706357a95e0c4253de3dc4dc150`
- Problem：`5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126`
- Context：`ca563dd37a9d831c6d5a693be0db07cfe0e23bea07c4c3de22706e192ba35f09`
- Batch：`37b61a4b-780f-4923-b9d5-d5d3afe4e52f`

真实运行目录为 `/home/robot/TAG_CH2_C4_1_C2_VERIFY_2_FULL_M3_20261124`，原始批次文件保留在该仓库外目录；本仓库只提交结构化摘要和关系表。

## 2. FM-A/F​​M-B 结果

FM-A 已修复并离线验证：Graph 确认先消费真实 `observe_graph()`，再计算相对 steady 时间；成功审计包含 `last_observation_status`。被动 Graph 独立验证器按观测负载重新分类状态，未将生产者自报状态作为唯一依据，并在非连续有效观测时重置稳定性区间。AV-T2、AV-T4 以及 C++ Graph F-T1…F-T6/GF-T1…GF-T6 通过。

FM-B 使用固定 Jazzy Debug 环境构建，以下 5 项 CTest 通过：

`test_tag_ch2_planner_query_contract`、`test_tag_ch2_planner_action_executor`、`test_tag_ch2_graph_confirmation`、`test_tag_ch2_c4_1_c2_fix_1`、`test_tag_ch2_c4_1_c2_fix_1_patch_1`。

运行时的 `source_identity.json` 记录真实运行使用 `6ca9ca7...`；本报告后续的离线验证器修正确认不追溯改变这次已完成运行的源码身份。

## 3. FM-C 一次真实 M=3 运行

完成预检查后启动一个新 Batch，未启动 Explorer、未发送 `NavigateToPose`，仅允许受控查询 Runner。Coordinator 调用一次，最多按协议执行 9 条关系；实际在第二条有效 Action 后遇到第三条关系的安全恢复阻断并停止，没有重试、没有第二环境。

| 指标 | 实际结果 |
|---|---|
| 计划关系 | 9 |
| 已尝试关系 | 2 个已提交 Action，另 1 个尝试在提交前进入恢复 |
| Action 提交 | 2 |
| SUCCESS/有限代价 | 1（0→2，`2.8370359249502677`） |
| 合法 NO_VALID_PATH | 1（0→1，无有限代价） |
| NOT_QUERIED | 6 |
| Batch 状态 | `RECOVERY_REQUIRED`，未完成 |
| cleanup | `PASS`，所有受控进程有界退出 |
| `NavigateToPose` | 0 |

第三条关系 0→3 的 attempt 审计为 `STOP_INVALID`，`submission_count=0`，失败原因为 `GRAPH_DISCOVERY_TIMEOUT: publisher not yet discovered`。这不是 Action 失败，也没有伪造为查询失败；Coordinator 按安全门禁停止，保留恢复状态。第一、第二条实际 attempt 均有终态、独立 Execution Proof 和 H0 恢复 PASS。

0→2 的有限代价与此前单边真实证据完全一致，独立回归 PASS；0→1 的 `NO_VALID_PATH` 按合同作为可信失败状态保留，不用启发式代价替代。

## 4. FM-D 与资格结论

- `complete_preflight_status=PASS`；零 Action Graph 预检查 PASS。
- `relation_accounting_complete`：`false`（6 条关系未查询）。
- `query_coverage_complete`：`false`。
- `all_reference_costs_valid`：`false`（仅 1 条有限代价）。
- `C4_REFERENCE_COMPLETE`：未授予。
- `L3`：未授予。
- 正式参考矩阵：未生成。
- 严格地图同源：仍为 `NOT_VERIFIED`。

因此本次结果是 `FULL_M3_EXECUTION_BLOCKED`，不是完整 M=3 参考数据验收。阻断来自实际 Graph 发现超时后的安全恢复门禁；根据任务边界没有重试或扩大实验次数。

## 5. 证据与验证矩阵

| 项目 | 结果 | 证据 |
|---|---|---|
| Jazzy Debug 构建/NDEBUG | PASS | `/home/robot/TAG_CH2_C4_1_C2_VERIFY_2_FULL_M3_BUILD_20261124/deployment_ws` |
| 完整预检查 | PASS | `run/preflight_qualification.json`、`run/zero_action_graph_result.json` |
| Graph 独立复核 | PASS | `run/graph_independent_check.json` |
| H0/Planner/身份 | PASS | `run/h0_check_summary.json`、`run/post_graph_environment_check.json` |
| 真实 Action 0→1 | PASS（可信 NO_VALID_PATH） | 外部批次 attempt `e0658db...`，摘要见关系表 |
| 真实 Action 0→2 | PASS（L2_QUERY_VALID） | 外部批次 attempt `ce439dac...`，代价回归 PASS |
| 安全恢复 0→3 | PASS（正确阻断） | 外部批次 attempt `05bd835...`，`STOP_INVALID` |
| 有界清理 | PASS | `run/environment/cleanup_audit.json` |
| 结构化运行结果 | FAIL/阻断（真实结果） | `run/run_result.json` SHA-256 `4ef2ffebbdb7c866b0bf81152ad87cd2352e98f38db5370fdd21e1859d4cfe20` |
| M=3 完整资格 | NOT_GRANTED | `run/c3_full_m2_query_diagnostic.json` SHA-256 `aad312272c4c9306f6a7967b9271ec79f2c45e46c8fd4f4284ad9f41ac299bd3` |

完整逐关系结果见 [`TAG_CH2_C4_1_C2_VERIFY_2_FULL_M3_RELATION_SUMMARY.csv`](TAG_CH2_C4_1_C2_VERIFY_2_FULL_M3_RELATION_SUMMARY.csv)，机器摘要见 [`TAG_CH2_C4_1_C2_VERIFY_2_FULL_M3_TEST_RESULT.json`](TAG_CH2_C4_1_C2_VERIFY_2_FULL_M3_TEST_RESULT.json)。

## 6. 运行依赖与边界

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式脚本、探针、协调器和验证器均在算法仓库；Docker/ROS/Nav2 为已记录的外部依赖。大型原始 ROS/attempt 证据保留在仓库外运行目录，不提交构建产物或日志。FM-C 之后没有再次启动环境，没有发送额外 Action，没有修改 Explorer，不进入 C4-3 或 D 阶段。

## 7. 历史摘要勘误

本次同步修正 `TAG_CH2_C4_1_C2_VERIFY_1_GRAPH_FIX_1_ACTION_VERIFY_REPORT.md` 及其结构化结果中被动 Graph 的摘要引用：Action-VERIFY 实际为 27 次观察、1315 ms；22 次、1060 ms 属于此前 PREPARE-VERIFY。原始证据未修改，未重新执行历史 Action。

## 8. Git 交付状态

本地已生成提交 `13b8979fcffdb4ea9c3123d65ddaf17ced65c851`（包含前一提交 `67ccb8eb1da89a3d753154174aabde8c7d9c01b1`）。两次 `git push origin main` 均因当前网络到 GitHub 的 TLS 握手错误失败；远程 `origin/main` 仍为 `6ca9ca7d112a862741803936f93a118600f948dc`。工作区无未提交修改。该网络问题不影响本地证据和测试结果，但正式远程交付状态为 `INCOMPLETE`，恢复网络后只需推送现有两个提交，不应重新运行真实 M=3。
