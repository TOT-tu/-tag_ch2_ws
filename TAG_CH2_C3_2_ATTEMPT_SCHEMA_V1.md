# TAG_CH2 C3-2 attempt schema V1

状态：C3-2.1离线契约。本文不声明已完成真实M²查询、真实ROS证据或L3资格。

## 1. 批次计划

批次目录为：

```text
batch_<batch_id>/
  batch_manifest.json
  batch_ledger.jsonl
  attempts/<attempt_id>/
    attempt_manifest.json
    controlled_request.json
    controlled_query_audit.json
```

`batch_manifest.json`绑定严格C1 loader产生的 `problem_id`、已验证C2 Context的 `reference_context_id`、UUIDv4 `batch_id`、`attempt_schema_version=1`、节点数量和M²数量。合法有向集合固定为：

```text
{(0,j) | 1<=j<=M} ∪ {(i,j) | 1<=i,j<=M, i!=j}
```

计划按 `(source_node_id,target_node_id)`数值升序排列。每条记录包含原C1 `relation_index`、端点、C1关系SHA身份和 `planned_sequence`。`relation_index`不是排序位置推导值，正反向关系各自独立。

## 2. Attempt身份与文件

attempt身份对象为：

```json
{
  "schema": "tag_ch2_c3_attempt_identity_v1",
  "batch_id": "<UUIDv4>",
  "relation_identity": "<sha256>",
  "attempt_sequence": 0
}
```

`attempt_id`是现有C1 `canonical()` + `encoded()`规则对该对象进行SHA-256；不使用路径、PID、时间或字符串拼接。默认 `attempt_number=1`，C3-2.1不支持自动重试。离线分配的 `query_id=attempt_sequence+1`仅是通用正整数分配规则，C3-2.2才传入实际查询入口，不使用旧的 `source*100+target+1`公式。

`attempt_manifest.json`自身不自引用SHA，至少包含批次/Context/关系身份、attempt序号、attempt ID、query ID、request/audit相对引用及SHA、`evidence_type`、`attempt_status`和失败原因。request和audit必须实际存在、摘要匹配，且双方的批次、关系、query ID一致。

`evidence_type=SYNTHETIC_TEST`只可用于本阶段离线诊断，输出资格固定为 `NOT_GRANTED`；本阶段不产生 `REAL_ROS_VERIFIED`。

## 3. Action和cleanup合同

正式audit的 `action` 必须分离保存：

```text
observed_action_terminal
observed_planner_error_code
timeout_locked
effective_query_status
goal_sent
goal_accepted
action_terminal_confirmed
cleanup_status
cancel_requested
cancel_response_received
cancel_response_accepted
```

`SUCCESS`要求未锁定超时、原始 `SUCCEEDED`、错误码0、最终状态SUCCESS、Goal已接受、终态已确认、cleanup为 `NOT_REQUIRED=0`。`NO_VALID_PATH`要求 `ABORTED+208`、未锁定超时、终态确认；不产生参考代价。`TIMEOUT`以客户端 `timeout_locked=true`为准，即使迟到原始终态为 `SUCCEEDED+0`，最终状态仍是TIMEOUT且没有参考代价；若清理后有确认终态可使用 `CONFIRMED=3`。`CANCELED`要求原始取消终态。无法可靠区分原始终态和最终状态时拒绝可信完成资格。

cleanup枚举遵循C++：0 `NOT_REQUIRED`、1 `CANCEL_PENDING_HANDLE`、2 `CANCEL_REQUESTED`、3 `CONFIRMED`、4 `UNCONFIRMED`。1、2、4不能冒充完成清理；3必须同时有超时/清理和Action终态证据。

已知C3-2.2最小接口缺口：`PlannerActionExecutor`在超时锁定后可能只保存新的有效状态，未独立保留迟到Action的实际终态和原始Planner错误码；同时需核对cancel请求/响应字段是否完整进入audit。本阶段不修改C++执行器。

## 4. 不可变发布与事件日志

批次和attempt均使用同文件系统私有staging、逐文件fsync、目录fsync、Linux `renameat2(RENAME_NOREPLACE)`、父目录fsync和发布后回读。已存在目标拒绝覆盖，失败只清理本次staging。

`batch_ledger.jsonl`为追加日志，事件至少包括：

```text
BATCH_CREATED
QUERY_INTENT
QUERY_SUBMISSION_OBSERVED
ATTEMPT_COMMITTED
BATCH_STOPPED
BATCH_COMPLETED
```

每条事件含连续 `event_sequence`、`batch_id`，适用时含attempt和relation身份。`QUERY_INTENT`必须先于提交观察和attempt提交。事件重放拒绝重复关系、未知attempt、错误顺序、序号断裂、未知事件和损坏尾记录。

事件状态与路径结果状态分离：`NOT_QUERIED`、`IN_FLIGHT`、`COMMITTED`、`BLOCKED`、`RECOVERY_REQUIRED`不是Nav2结果。存在QUERY_INTENT但没有可信ATTEMPT_COMMITTED时保持 `RECOVERY_REQUIRED`，不得自动改为NOT_QUERIED或自动重试。只有明确BATCH_STOPPED且无后续查询意图的剩余关系才可保持NOT_QUERIED。
