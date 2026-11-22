# TAG_CH2-C4-1-C2 阶段报告

## 1. 正式结论

任务状态：`BLOCKED（真实运行触发安全门禁，已停止且未重试）`。

静态认证和独立 `PREPARE_ONLY` 均通过。正式 M=3 Batch 计划了 9 条关系，并在同一受控 Planner 会话中提交了前 5 条关系的 `ComputePathToPose`。第 6 条关系 `2→1` 的预提交资格检查观察到 `map_publishers=0`，审计原文为 `controlled instance ownership is not unique`；该关系未发送 Goal，Runner 将其标记为 `STALE / STOP_INVALID / RECOVERY_REQUIRED`，Coordinator 随即停止。没有自动重试、没有第二个 Batch、没有后续 Action。

因此，本阶段属于任务定义的结果 C：未形成完整 9 关系 Batch，未生成正式参考矩阵，也未授予 L3。4 条成功路径的统一代价已用生产 `independent_path_cost()` 路径独立复算通过；1 条可信 `NO_VALID_PATH` 保持空代价。

## 2. 输入、环境与身份

- 开发与真实执行源码：`e4848ae29cf0d8467b04e49ea1467204b0bedb63`
- 探索器源码（仅作为冻结来源身份，未修改、未启动 Explorer）：`37db975e0ec26cba504a194b0d5dad2a22d6d012`
- Problem ID：`5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126`
- `candidate_count=3`，`effective_horizon=3`，`legal_relation_count=9`
- OccupancyGrid SHA-256：`0fdd6c67c361d957e0f80ed1b0ce486e271575e4dc2a547a211c79c2393e2b96`
- Raw Costmap SHA-256：`82aee64c0e70dc2245f282959cdd58ba5b9119557f2e9650ec2d813c356ba542`
- Docker：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- Probe SHA-256：`b18d5f54275b32b258b2fe7bbad9c5f1f24bbb4ecf1d3f2dfe7688ec54df2700`
- ROS Domain：`190`；容器网络：`none`
- Controlled Context ID：`5f5f310cfad96332f9153a6a06e6aa0b1decb73125935e1b82a49e7ec0bb93a0`
- Context 目录：`/home/robot/TAG_CH2_C4_1_C2_REAL_M3_VERIFY_20261122.BodIVW/formal_batch/run/environment/contexts/reference_context_5f5f310cfad96332f9153a6a06e6aa0b1decb73125935e1b82a49e7ec0bb93a0`
- Planner 实现身份：`13a78c8d127b95110f11a5825bd2c91d2cee69262cc44752275efd98d00ca3f2`
- Planner 配置身份：`71fa7289f58fb08f48f66eeba2d52aab228a134458941b7a009070a93a84776e`
- Controlled Costmap 基准内容哈希：`5fdb373ca29372c5489a3ca3694a94be85f8a68c88db57a1c522c477a29f1930`
- `SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`

严格 C1 Loader 重新执行通过，冻结内容往返与 9/9 关系覆盖通过。运行前 SHA 围栏覆盖选定 C1、同次 C1 采集的另两个问题、历史 C3 候选/L3、Probe 和正式运行脚本。

## 3. PREPARE_ONLY

实际命令：

```bash
bash scripts/c3/run_c3_2_2_c3.sh \
  --problem /home/robot/TAG_CH2_C4_1_C1_REAL_M3_CAPTURE_20261122.HkiXyB/attempt_01/c1_export/problem_5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126 \
  --output /home/robot/TAG_CH2_C4_1_C2_REAL_M3_VERIFY_20261122.BodIVW/preflight
```

退出码 `0`。`mode=PREPARE_ONLY`、`status=PASS`、`real_action_submitted=false`、`coordinator_run_called=false`、`H0_PREFLIGHT=PASS`、计划及请求绑定 `9/9`，容器清理 `PASS`。预检目录和正式运行目录相互独立；正式运行重新创建了自己的 Context。

## 4. 正式真实 Batch

实际命令：

```bash
bash scripts/c3/run_c3_2_2_c3.sh \
  --problem /home/robot/TAG_CH2_C4_1_C1_REAL_M3_CAPTURE_20261122.HkiXyB/attempt_01/c1_export/problem_5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126 \
  --output /home/robot/TAG_CH2_C4_1_C2_REAL_M3_VERIFY_20261122.BodIVW/formal_batch \
  --execute-full-m2
```

- 退出码：`1`（安全停止）
- Batch ID：`20c039c3-1675-4d82-8323-9870a85c4dfd`
- Batch 目录：`/home/robot/TAG_CH2_C4_1_C2_REAL_M3_VERIFY_20261122.BodIVW/formal_batch/run/batches/batch_20c039c3-1675-4d82-8323-9870a85c4dfd`
- planned / recorded：`9 / 9`
- attempted / committed：`5 / 5`
- Action 提交：`5`
- 成功有限代价：`4`
- `NO_VALID_PATH=1`，`TIMEOUT=0`，`NOT_QUERIED=3`
- `batch_completed=false`，`batch_stopped=true`，`recovery_required=true`
- 容器和受控 Planner/Map 进程清理：`PASS`

`run_result.json` 顶层的 `real_action_submitted=false` 和 `coordinator_run_called=false` 是异常路径下未回填的默认值，不能用于本轮实际计数。真实提交数由 Ledger、逐 Attempt 审计、Execution Proof 及 `c3_full_m2_query_diagnostic.json` 交叉确定为 5。该证据表达限制未在本任务中修改。

### 4.1 第 6 条关系的阻断

第 6 条关系的 `pre_query_qualification.json` 本身记录 `status=PASS`，但随后 Probe 审计的实例所有权快照中 `send_goal_services=1`、`get_costmap_services=1`、`clear_services=1`、`map_publishers=0`。审计结果为：

```text
goal_sent=false
submission=NOT_SUBMITTED
effective_query_status=STALE
reason=controlled instance ownership is not unique
status=STOP_INVALID
relation_state=RECOVERY_REQUIRED
```

Fixed Map Source 进程在先前资格快照中仍为存活状态，但第 6 条关系检查时未发现正式 Map publisher。现有证据不足以判定是发布端退出、DDS发现瞬态还是其他原因，根因记为 `ROOT_CAUSE_NOT_DETERMINED`。为遵守安全边界，本轮没有重新启动、重新发现或重试。

## 5. 逐关系结果

| 关系 | Query | Attempt | 结果 | Action | H0/恢复 | 参考代价 | 独立复算 |
|---|---:|---|---|---|---|---:|---|
| 0→1 | 1 | `017cedd9…` | `NO_VALID_PATH` | 已提交、终态确认 | PASS | null | 不适用，可信失败 |
| 0→2 | 2 | `01c9367a…` | `SUCCESS` | 已提交、终态确认 | PASS | 2.8370359249502677 | PASS |
| 0→3 | 3 | `5df7763b…` | `SUCCESS` | 已提交、终态确认 | PASS | 3.1730172590506 | PASS |
| 1→2 | 4 | `f7c0e8ca…` | `SUCCESS` | 已提交、终态确认 | PASS | 1.9919942854855912 | PASS |
| 1→3 | 5 | `2f0529d3…` | `SUCCESS` | 已提交、终态确认 | PASS | 1.4559779122743737 | PASS |
| 2→1 | 6 | `73680f1b…`（work） | `STALE / RECOVERY_REQUIRED` | 未提交 | FAIL | null | 不适用 |
| 2→3 | — | — | `NOT_QUERIED` | 未提交 | 未运行 | null | 未运行 |
| 3→1 | — | — | `NOT_QUERIED` | 未提交 | 未运行 | null | 未运行 |
| 3→2 | — | — | `NOT_QUERIED` | 未提交 | 未运行 | null | 未运行 |

完整身份与 SHA 见 `TAG_CH2_C4_1_C2_RELATION_SUMMARY.csv` 及仓库外原始 Attempt。

## 6. 离线复验、矩阵与 L3

在 ROS 和容器退出后，用 `verify_formal_batch(...)` 对本轮正式输入执行只读来源验证。验证器正确返回：

```text
BATCH_NOT_COMPLETE
status=RECOVERY_REQUIRED
completed=false
committed_attempt_count=5
```

该拒绝是预期安全结果，不是完整来源验证通过。随后仅对 4 条实际 `SUCCESS` 的已保存路径调用生产 `compare_independent_success()` / `independent_path_cost()`：`4/4 PASS`。数值环境为 Python `3.10.12`。`NO_VALID_PATH` 未被填入启发式代价。

由于 Batch 不完整且仅有 `4/9` 有效有限参考代价：

- `reference_matrix_id=NOT_GENERATED`
- 正式候选矩阵：`NOT_GENERATED`
- 候选六文件 SHA：`NOT_GENERATED`
- L3 状态：`NOT_ELIGIBLE`
- L3 证书目录及三文件 SHA：`NOT_GENERATED`
- `FULL_EVIDENCE_VERIFIED=false`

未调用发布器创建伪完整候选，也未运行不具备前置条件的 L3 授权流程。

## 7. C2-T1—C2-T12

| 测试 | 结果 | 实际证据 |
|---|---|---|
| C2-T1 | PASS | 严格 C1 Loader 与运行前 SHA 围栏 |
| C2-T2 | PASS | 两次 Deployment Identity、Git、镜像与 Probe |
| C2-T3 | PASS | PREPARE_ONLY Planner/Context/H0/9 边计划 |
| C2-T4 | PASS | 预检零 Action、清理 PASS |
| C2-T5 | FAIL | 5/9 Action 提交后安全停止；Batch 未完成 |
| C2-T6 | PASS | 5/5 已提交 Action 均终态确认；第 6 条未提交 |
| C2-T7 | FAIL | 第 6 条关系预提交所有权检查未发现 Map publisher |
| C2-T8 | FAIL | 完整 9 Attempt/Proof 不存在，正式验证器拒绝 |
| C2-T9 | PASS | 4/4 成功路径独立复算；1 条可信失败保持 null |
| C2-T10 | NOT_ELIGIBLE | 未生成矩阵 |
| C2-T11 | NOT_ELIGIBLE | 未生成 L3 证书 |
| C2-T12 | PASS | 受保护输入运行前后 47/47 SHA 一致；依赖覆盖见下节 |

本任务无适用的 `scripts/verification/stages/<stage_id>.json`，因此没有以无关阶段门禁替代上述真实专项矩阵。没有修改生产源码或测试逻辑，也没有运行无关 CTest。

## 8. 最小充分证据

仓库外持久证据目录：`/home/robot/TAG_CH2_C4_1_C2_REAL_M3_VERIFY_20261122.BodIVW`。

| 证据 | 类型 | SHA-256 |
|---|---|---|
| `preflight/execution.log` | ORIGINAL_LOG | `b3374a98fc5f2caea881780273b085eda14e02742ff7b3616bab1bf916570f4c` |
| `preflight/run/run_result.json` | STRUCTURED_TEST_RESULT | `4a4d67a182eb7c2643f68023e22967d8dd11915f4e7ceee64d0ce96fecc5476d` |
| `formal_batch/execution.log` | ORIGINAL_LOG | `c1dba258afaf1812e8219af4a326f086ba37cf47b752c9ba3276190e5c1d0a15` |
| `formal_batch/run/run_result.json` | STRUCTURED_TEST_RESULT | `74acd66366d13e40c40706079b409bdf60abf704aec25377dbf1ba8d2dba30a3` |
| `formal_batch/run/c3_full_m2_query_diagnostic.json` | STRUCTURED_TEST_RESULT | `6d5f8be30d3a0453b7e9ae4ba709f47bc9f8d7c3d07716e11caf5adf0fbf59fe` |
| `validation/source_verification.json` | STRUCTURED_TEST_RESULT | `be79243d1613f13c8edd5f37ce0cd90f63495760e786766c444d7a18593a95e0` |
| `validation/independent_recomputation.json` | STRUCTURED_TEST_RESULT | `769052872993ca13e1cb5f5ce497f6718dcc050adbf539004dd5ec60eef16363` |
| `pre_sha256_inventory.json` | STRUCTURED_TEST_RESULT | `68bd74c3d0e96276f1b2e2748b21672583fa8450a13c9451d9786fa505c8d944` |
| `post_sha256_inventory.json` | STRUCTURED_TEST_RESULT | `5d0271c4d7f9cdc41542a93d953f2f9a02dd141bd8ecc801c937b0a02545909b` |
| `evidence_sha256_inventory.json`（110 个文件） | STRUCTURED_TEST_RESULT | `082c91131369a372ae1ddac64a3bbaf06e512bf356aacb09ff23e64af37836d3` |

运行前后围栏：`changed_count=0`、`missing_count=0`、`status=PASS`。大型真实 ROS 输出、地图、Context、Attempt 和完整日志保留在上述仓库外目录，不提交 Git。

## 9. RUNTIME_DEPENDENCY_GIT_COVERAGE

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口为已跟踪的 `scripts/c3/run_c3_2_2_c3.sh`，其 Coordinator、Runner、Execution Proof、Context、正式 Batch 验证器、候选构建器及 L3 工具均来自执行提交 `e4848ae…`，运行前工作区干净且 Deployment/Source Identity 绑定到 Git 对象。此次未新增或修改任何运行依赖。

本轮提交仅包含阶段报告、结构化测试结果、门禁摘要和逐关系摘要。仓库外保留的是原始真实地图/ROS 证据、运行日志、Docker/ROS 外部环境及其 SHA 库存；没有仅位于仓库外而又是正式流程必需的自编写脚本。

Skill 源路径和活动路径均解析到 `/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`，SHA-256 均为 `38d4aebeac4ee1e1fcc9053b96c0de72e3f4f7faa9316c76f7a2e38b4952f2d1`，内容一致，策略标记已读取。

## 10. 遗留问题与科学边界

1. 第 6 条关系时 Map publisher 从 ROS graph 中消失的根因尚未确定；在另行审查和授权前不得重跑本 Problem。
2. 正式异常路径顶层 `real_action_submitted` / `coordinator_run_called` 没有反映已发生的部分执行；审查必须使用 Ledger/Attempt/diagnostic。该问题没有影响安全停止和实际提交计数，但影响摘要字段可读性。
3. 本阶段没有得到完整有限参考矩阵，不满足 L3，也不满足 `C4_1_C2_REAL_M3_REFERENCE_QUALIFIED`。
4. 即使局部路径真实可复算，也不能声称严格地图同源、全局路径最优、风险模型有效或选择性查询策略更优。

完成本报告后停止；不自动重试、不切换问题、不进入 C4-2/C4-3/D。
