# TAG_CH2-C4-1-C2-VERIFY-3-FULL-M3-ROBUST 运行证据报告

## 状态

`INCOMPLETE`：本次唯一正式批次已执行并完成有界清理，但 9 条关系未全部完成，不能授予 FULL-M3/L3 资格。证据包仅整理实际运行结果，不重写或补造失败关系。

## 1. 运行身份

- 算法仓库源码：`25e5fb7c9d7ac94ab2f321204edb6c5aa01fbc09`。
- 探索器源码：`37db975e0ec26cba504a194b0d5dad2a22d6d012`。
- Docker 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- 受控批次：`e9983470-fd54-4904-aaba-c0fa28622356`。
- 输出目录：`/home/robot/TAG_CH2_C4_1_C2_VERIFY_3_FULL_M3_ROBUST_20261124_R2`。
- `runner_invocation_count=1`；没有重试、第二批次或第二次 ROS 启动。

## 2. 执行结果

正式计划为 9 条有向关系。实际开始 4 条，其中 3 条提交了真实 `ComputePathToPose`，第 4 条在提交前因图服务身份不匹配被安全阻断；其余 5 条未开始。批次状态为 `RECOVERY_REQUIRED`，`batch_completed=false`，`l3_granted=false`，容器退出码为 1（Coordinator 安全停止），清理审计为 `PASS`。

| index | relation | query | submission | result | qualification | H0 restore |
|---:|---|---:|---|---|---|---|
| 0 | 0→1 | 1 | confirmed | `NO_VALID_PATH` | `L2_BASELINE_VERIFIED` | PASS |
| 1 | 0→2 | 2 | confirmed | `SUCCESS`, cost `2.8370359249502677` | `L2_QUERY_VALID` | PASS |
| 2 | 0→3 | 3 | confirmed | `SUCCESS`, cost `3.1730172590506` | `L2_QUERY_VALID` | PASS |
| 3 | 1→2 | 4 | not submitted | `STOP_INVALID` / `GRAPH_SERVICE_IDENTITY_MISMATCH` | `RECOVERY_REQUIRED` | FAIL |
| 4–8 | 1→3, 2→1, 2→3, 3→1, 3→2 | 5–9 | not started | `NOT_QUERIED` | — | — |

### 关于用户指定的“0→3 未成功 Attempt”

本次实际导出的 `relation_index=2, query_id=3, 0→3` 审计状态是 `PASS`，并且真实 Action 已提交；原始证据中不存在一个同身份的未成功发布 Attempt。唯一未提交失败 Attempt 是 `relation_index=3, query_id=4, 1→2`，其 `failure_reason` 为 `GRAPH_DISCOVERY_TIMEOUT: required service identity mismatch`。证据包中的 `derived_graph_statistics.json` 明确记录了这一身份核查结果，未通过改写关系或伪造 JSON 来满足不符的描述。

## 3. Graph 观察与进程存活

Graph 统计来自导出的完整 `controlled_query_audit.json`，不是手工样本：

- 0→1：45 次、2233 ms；状态计数 `GRAPH_NOT_YET_DISCOVERED=38`、`GRAPH_SOURCE_METADATA_PENDING=2`、`GRAPH_SERVICE_NOT_YET_DISCOVERED=2`、`GRAPH_VALID=3`；Publisher 数量 0/1 分布为 38/7；完整 Publisher 曾出现；GID 集合大小 1。
- 0→2：15 次、711 ms；状态计数 5/2/5/3；Publisher 数量 0/1 分布为 5/10；完整 Publisher 曾出现；GID 集合大小 1。
- 0→3：63 次、3151 ms；状态计数 `GRAPH_NOT_YET_DISCOVERED=59`、`GRAPH_SOURCE_METADATA_PENDING=1`、`GRAPH_VALID=3`；Publisher 数量 0/1 分布为 59/4；完整 Publisher 曾出现；GID 集合大小 1。
- 实际失败 1→2：5 次、203 ms；状态计数 `GRAPH_NOT_YET_DISCOVERED=2`、`GRAPH_SOURCE_METADATA_PENDING=1`、`GRAPH_SERVICE_NOT_YET_DISCOVERED=1`、`GRAPH_SERVICE_IDENTITY_MISMATCH=1`；Publisher 数量 0/1 分布为 2/3；GID 集合大小 1；服务计数始终为 0/0/0。

每个 Attempt 的 `probe_liveness_before.json` 与 `probe_liveness_after.json` 均记录 Fixed Map Source PID/PGID 59、Planner PID/PGID 73，`alive=true`、`returncode=null`，且 Graph 中 `owned_processes_alive=true`。因此，按现有原始记录，失败时两者在 probe 前后均存活；没有证据表明失败由进程退出造成。清理阶段随后对两者发送 SIGTERM 并正常退出，详见 `cleanup_audit.json`。

## 4. 证据文件与 SHA-256

证据包目录：`TAG_CH2_C4_1_C2_VERIFY_3_FULL_M3_ROBUST_ARTIFACTS/`。`artifact_manifest.json` 列出每个文件的原始路径、字节数和摘要；`derived_graph_statistics.json` 是基于原始审计派生的统计，未冒充原始证据。

失败 Attempt（实际为 1→2，`c465fda9bed4c41001c3e93023e1773fb6e5a15dbd603b366268b168a265c0ca`）：

- `controlled_query_audit.json`: `c76105eedc85d585c2a629b58bc1b6074f1e7235ebc4e8837643a7cb5da3cf33`
- `pre_query_qualification.json`: `62c4d7ffc5a7933c5e4ee138d54df44c8013e3dd02bff08e78f5907e6b9e0e8f`
- `controlled_request.json`: `73723e3fd621c27dbeefb8a2c88fc1b04c0cccf5c04d084bc4f6ad6eb8098e17`
- `probe_liveness_before.json`: `64636ac6c7ddc668b8a6f7bcf30479ea34b9c8c8f228bff5747cb122d1076791`
- `probe_liveness_after.json`: `fa435912d4ca1410b3c77606f93635543ce19b305eaea5b76d7ad1d3445bdfda`
- `probe.log`: `3f03b54b0d7a61c53d04e6661d12ff7f23faf23aa2007f5230a17a38bf54832e`

前两条成功提交关系的审计、资格和 Publisher GID 均保留在同一证据包；其具体关系级摘要见 `relation_summary.csv` 和 `derived_graph_statistics.json`。

## 5. 资格结论与边界

- `complete_preflight_status=PASS`，受控 Planner 初始身份通过。
- 真实 Action 证据：3 次确认提交，属于 `REAL_ROS_VERIFIED`；其中 2 次取得有限成功代价，1 次为可信 `NO_VALID_PATH`。
- 关系记账和查询覆盖均不完整，不能生成完整 9 条参考矩阵，不能授予 L3 或 `FULL_M3`。
- `source_map_association=NOT_VERIFIED`；本次不宣称严格地图同源。
- 本次没有修改生产源码、历史运行证据或探索器源码；没有重新编译、没有重新启动 ROS、没有执行额外 Action。

## 6. Git覆盖与交付

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。本次报告和小型结构化原始证据均位于算法仓库；正式运行依赖的脚本与源码已在冻结提交 `25e5fb7...` 中。Docker、ROS Jazzy、固定问题输入和原始大型运行目录属于外部/仓库外证据，身份与路径已记录。

本报告及 `TAG_CH2_C4_1_C2_VERIFY_3_FULL_M3_ROBUST_ARTIFACTS/` 是本任务授权提交范围。真实运行原始日志仍保留在仓库外运行目录。

