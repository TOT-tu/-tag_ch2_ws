# TAG_CH2-C4-1-C2-VERIFY-1-DIAG-2

## 状态

`C4_1_C2_VERIFY_1_DIAG_2_ANALYSIS_COMPLETED`

本阶段仅进行了离线证据分析和 Python 结果序列化修复。未启动 ROS、Docker、Nav2 或 Explorer，未发送任何 Action，未修改 C++ Probe、C1 数据、Context、Request 或原始 Audit。

## D2-A：Publisher 身份诊断

分析命令读取了同一 Attempt 的 `pre_query_qualification.json` 和 `controlled_query_audit.json`，并逐字段比较 Python 预检 Publisher 与 C++ 三次观察中的最后一个 Publisher。

原始证据目录：
`/home/robot/TAG_CH2_C4_1_C2_VERIFY_1_REAL_ACTION_20261123_01/run/diagnostic_request_bundle/work/291d7308e2c4c7c57ba6ffe8ee9b1e9c36a437390e3d1163f6b5ca3deb196b0f`

| 字段 | Python 预检值 | C++ 最后观察值 | 结果 |
|---|---|---|---|
| `node_name` | `fixed_map_source` | `_NODE_NAME_UNKNOWN_` | `MISMATCH` |
| `node_namespace` | `/reference` | `_NODE_NAMESPACE_UNKNOWN_` | `MISMATCH` |
| `topic_type` | `nav_msgs/msg/OccupancyGrid` | `nav_msgs/msg/OccupancyGrid` | `MATCH` |
| `reliability` | `RELIABLE` | `RELIABLE` | `MATCH` |
| `durability` | `TRANSIENT_LOCAL` | `TRANSIENT_LOCAL` | `MATCH` |
| `gid` | `010f7f013c00cdf00000000000001303` | `010f7f013c00cdf00000000000001303` | `MATCH` |

GID 长度均为 16 字节，差异索引为空；没有截断、排序或忽略字节。Python 和 C++ Publisher 数量均为 1。

C++ Graph 观察时序为：

- 0 ms：Publisher 数量 0；
- 50 ms：Publisher 数量 0；
- 101 ms：数量 1，GID 已出现，但节点名和命名空间未知。

`graph_confirmation.observation_count=3`、`elapsed_ms=101`。源码中的 `same_publisher()` 对六字段全部精确比较；`confirm_graph_discovery()` 对 `GRAPH_SOURCE_IDENTITY_MISMATCH` 立即 `break`。因此实际分类是：

```text
GRAPH_FAIL_FAST_ON_IDENTITY_MISMATCH
```

虽然异常字符串包含 `GRAPH_DISCOVERY_TIMEOUT`，但这不是等待 3 秒后的真实超时证明。

### 生命周期证据

同一运行目录中的 `owned_processes.json`、Map/Planner 日志及清理审计显示 Fixed Map Source 和 Planner 均由受控环境启动，并在最后由正常清理终止。没有 Publisher 重建或提前退出的直接证据，因此：

```text
PUBLISHER_LIFECYCLE_NOT_CONFIRMED
```

诊断分类：

```text
GRAPH_IDENTITY_DIAGNOSIS = ROOT_CAUSE_NOT_DETERMINED
LEADING_HYPOTHESIS = DDS graph endpoint metadata was incomplete when the C++ observer inspected it
ROOT_CAUSE_CONFIDENCE = FIELD_DIFFERENCE_CONFIRMED_ONLY
```

已确认的是字段差异，不是 Publisher 被重建。最小后续方案是：在下一次真实验证前，针对“Publisher 数量为 1、GID/QoS/类型匹配但节点名或命名空间仍为未知”的状态增加有界、只读的重新观察；未知字段不得被当作匹配，最终提交前仍必须再次完成六字段身份认证。若最终无法获得完整节点身份，应继续拒绝提交。此方案不修改本阶段 C++。

## D2-B：Python 序列化修复

修改文件：`scripts/c3/c4_1_c2_verify_1_single_action.py`

新增函数：`execution_observation_to_json()`。

该函数要求实际输入为 `PreboundQueryExecution`，逐 dataclass 字段复制；仅将 `pathlib.Path` 转为字符串，保留整数、布尔值和字符串类型，不改变原对象。正式入口现在使用 `execution.execution_observation`，不再访问不存在的 `RunnerResult.execution_status`，并通过生产 `save()` 路径保存。

离线专项测试：`scripts/c3/tests/test_c4_1_c2_verify_1_diag_2.py`

- 使用真实 `PreboundQueryExecution`（Path 字段为实际 Path 对象）；
- 嵌套 `run_result` 保存并 `json.loads` 回读；
- 检查路径、SHA、Context、Docker、Planner、执行状态、返回码和三个运行时布尔字段；
- 检查原对象不可变；
- 检查 `STOP_INVALID`、零提交失败结果和异常信息不会被序列化错误覆盖；
- 对原始 Qualification、Audit、Request 做前后 SHA 校验。

结果：B-T1 至 B-T6 全部 PASS。

## 原始证据身份

- Audit SHA-256：`b15a3df25d3c5175afceaff9a68f848d1d60cf2118c2fc09ebfc71b36d09ba0c`
- Qualification SHA-256：`22f435fef456de492751b8837bfebd4d6255943d685ba3600aaa7ec289d90980`
- Request SHA-256：`6c5c27b03999e0e75ec52799ddcd4fec2fb8472bf0f5a3180b0808fccb23e46d`
- 原始证据前后字节一致：`PASS`
- `submission_count=0`，本轮未启动 ROS/Docker，未提交 Action。

## 测试矩阵

| 项目 | 结果 |
|---|---|
| D2-T1 原始 Audit/Qualification SHA | PASS |
| D2-T2 Publisher 六字段比较 | PASS |
| D2-T3 Graph 观察时序及 fail-fast 解释 | PASS |
| D2-T4 Map Source 生命周期 | PASS（结论为 `PUBLISHER_LIFECYCLE_NOT_CONFIRMED`） |
| D2-T5 根因与最小方案 | PASS |
| D2-T6 Path 序列化 | PASS |
| D2-T7 失败结果处理 | PASS |
| D2-T8 异常保存 | PASS |
| D2-T9 原始证据保护 | PASS |
| D2-T10 Git 交付 | 待本次提交完成后确认 |

## 产物与边界

- 结构化结果：[TAG_CH2_C4_1_C2_VERIFY_1_DIAG_2_RESULT.json](TAG_CH2_C4_1_C2_VERIFY_1_DIAG_2_ARTIFACTS/TAG_CH2_C4_1_C2_VERIFY_1_DIAG_2_RESULT.json)
- 门禁证据：[TAG_CH2_C4_1_C2_VERIFY_1_DIAG_2_GATE_EVIDENCE.json](TAG_CH2_C4_1_C2_VERIFY_1_DIAG_2_ARTIFACTS/TAG_CH2_C4_1_C2_VERIFY_1_DIAG_2_GATE_EVIDENCE.json)
- 外部原始证据：`/home/robot/TAG_CH2_C4_1_C2_VERIFY_1_REAL_ACTION_20261123_01`
- `RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本阶段离线诊断脚本、测试和报告均纳入本仓库；外部真实运行证据仅作为只读输入并记录 SHA。

本阶段修复不需要修改 C++，不需要重建 Probe。下一次真实 Action 的准入条件是：确认节点名/命名空间未知状态的最小有界观察策略并经审查；重新执行 PREPARE_ONLY；确认六字段身份完整匹配、H0 PASS、零提交预检查及清理 PASS 后，另行取得真实查询授权。
