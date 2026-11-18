# TAG_CH2 C3 参考数据格式 schema 1

状态：技术设计。本文定义未来 C3 产物，不声明任何 C3 数据已经生成或取得 L3。

## 1. 数据集与节点域

一个 C3 数据集只绑定一个已验证 C1 `problem_id` 和一个已验证 C2 `reference_context_id`。C1 候选数为 `M`；节点 `0` 是冻结机器人，节点 `1..M` 按 C1 `candidate_pool.json` 的既定顺序表示候选。合法关系集合为：

```text
E = {(0,j) | 1<=j<=M} union {(i,j) | 1<=i,j<=M, i!=j}
```

因此 `|E|=M²`。自环、目标为0的边和集合外节点均为结构性 `NOT_APPLICABLE`，不得查询、不得出现在主边表中，也不得用对称边填充。`i→j` 与 `j→i` 是两条独立关系。

## 2. 正式目录

```text
reference_dataset_<reference_matrix_id>/
  reference_manifest.json
  edge_reference_costs.csv
  reference_matrix.csv
  reference_status_matrix.csv
  provenance.json
  validation_report.json
```

原始 attempt、路径和 ROS 日志位于不可变运行证据目录，由 `provenance.json` 以相对逻辑名、SHA-256 和外部获取说明关联；不把大型证据复制进正式数据集。正式目录使用私有 staging、逐文件校验/fsync 和 `renameat2(RENAME_NOREPLACE)` 发布。

## 3. `edge_reference_costs.csv`

UTF-8、首行字段名、RFC 4180 引号规则、classic locale、浮点17位有效数字。固定按 `(source_node_id,target_node_id)` 数值升序排列，恰有 `M²` 行。字段如下：

| 字段 | 类型/单位 | 规则 |
|---|---|---|
| `schema_version` | integer | 固定 `1` |
| `problem_id` | 64位小写hex字符串 | 所有行相同 |
| `reference_context_id` | 64位小写hex字符串 | 所有行相同 |
| `source_node_id`,`target_node_id` | integer | 必须属于 E |
| `relation_identity` | 64位小写hex字符串 | C1规范化关系行的 SHA-256；必须由正式loader重算 |
| `final_status` | enum | 见第6节 |
| `l2_query_validity` | enum | `L2_QUERY_VALID`、`L2_BASELINE_VERIFIED`、`REFERENCE_DATA_INVALID`、`NOT_QUERIED` |
| `selected_attempt_id` | string/empty | 已执行关系必填；未查询为空 |
| `requested_start_x`,`requested_start_y` | binary64，m | 直接来自C1关系 |
| `requested_start_yaw` | binary64，rad | 直接来自C1关系 |
| `requested_goal_x`,`requested_goal_y` | binary64，m | 直接来自C1关系 |
| `requested_goal_yaw` | binary64，rad | 直接来自C1关系 |
| `frame_id`,`planner_id` | string | 与C1和Context一致 |
| `planner_use_start` | `true`/`false` | 当前schema 1要求 `true` |
| `target_information_gain` | integer或有限binary64 | C1目标收益；不得从日志重估 |
| `heuristic_cost` | finite binary64 | C1快速估计 `C^lower`，仅诊断，绝不补 `reference_cost` |
| `path_point_count` | integer/empty | 成功路径非空；若请求起终点距离大于 `epsilon`，至少2点且折线非退化；若距离不大于 `epsilon`，允许满足现有端点一致性合同的单点路径 |
| `path_polyline_length_m` | finite binary64/empty，m | 从保存XY序列复算 |
| `start_endpoint_deviation_m`,`goal_endpoint_deviation_m` | finite binary64/empty，m | 请求端点到路径首尾欧氏距离 |
| `refined_length_m` | finite binary64/empty，m | 三段长度之和 |
| `reference_cost` | finite binary64/empty | 统一访问代价；只在 `SUCCESS` 且L2有效时存在 |
| `attempt_audit_sha256` | 64位hex/empty | 选定attempt审计文件哈希 |
| `path_evidence_sha256` | 64位hex/empty | 保存的 `path_xy_polyline` 证据哈希；失败可空 |
| `failure_reason` | string/empty | 失败/未查询必填明确原因 |

CSV数值缺失使用空字段并由状态解释，不写字面量 `null`、`nan` 或无穷。成功行必须具有全部路径与代价值；其他状态的 `reference_cost` 必须为空。主表的 `heuristic_cost` 与 `reference_cost` 语义不同，验证器禁止二者互相替代。

每条合法关系默认只允许一次正式查询；C3-1验证器支持记录 `attempt_id`，但不提供自动重试。未经阶段指令预先授权的多个正式attempt直接拒绝形成有效矩阵；重复性诊断必须单独标记，不能从多个attempt挑选成功结果替换首次失败。严格有效矩阵进入正式数据集目录；`REFERENCE_DATA_INCOMPLETE` 和 `REFERENCE_DATA_INVALID` 只保留诊断数据，不进入有效矩阵命名空间。

## 4. 矩阵文件

两份矩阵均为 `(M+1)×(M+1)` 数据区，首行列标签 `node_id,0,1,...,M`，每行首列为行节点。行表示源，列表示目标。

- `reference_matrix.csv`：仅对 `final_status=SUCCESS`、`l2_query_validity=L2_QUERY_VALID` 且独立复算通过的合法边填写有限 `reference_cost`；失败、未查询和结构性无效格为空。
- `reference_status_matrix.csv`：每格必须有状态。合法边复制主表 `final_status`；自环和目标0固定为 `NOT_APPLICABLE`。

两个矩阵只能由已验证并排序的主边表确定性生成。验证器反向逐格核对；拒绝遗漏、重复、额外关系、行列标签错误、错误转置、对称复制、空状态或在无效格填数。

## 5. `reference_matrix_id`

使用 C1 的 `canonical()` + `encoded()` 规则（有限binary64大端hex标签、±0归一、键排序、紧凑UTF-8、数组保序）计算：

```text
reference_matrix_identity_v1 = {
  schema: "tag_ch2_reference_matrix_identity_v1",
  matrix_schema_version: 1,
  problem_id,
  reference_context_id,
  node_count: M+1,
  legal_relation_count: M*M,
  relations: [
    {source_node_id, target_node_id, relation_identity,
     final_status, l2_query_validity,
     reference_cost: finite-value-or-null}
    ...严格按(source,target)排序
  ]
}
reference_matrix_id = SHA256(canonical_encode(identity_object))
```

路径、目录、PID、ROS domain、创建时间、attempt ID、Action日志、等待耗时和原始文件位置不进入语义ID，归入 `provenance.json`。相同问题、Context和语义关系结果在重复运行中产生同一ID；不同attempt可形成不同provenance包，但不得覆盖已有正式目录。同名ID而内容、文件摘要或provenance绑定冲突时拒绝发布并报告碰撞/损坏。不同浮点结果或状态必然形成不同ID。

`reference_manifest.json` 保存上述identity对象、`reference_matrix_id`、四个正式文件（主边表、两份矩阵和provenance）的SHA-256、schema、资格结论和源绑定；manifest不自哈希。`provenance.json` 保存源problem、Context、证据目录、`run_result.json`摘要和全部attempt绑定。C2-3历史样本的每条attempt至少记录 `relation_index`、关系身份、只读派生attempt ID、request/audit相对引用及文件摘要、双方query ID和成功路径规范XY摘要；该派生ID不是C3-2正式attempt ID。未被选定的attempt不得删除。

验证分为两层：`STRUCTURE_VERIFIED`只证明数据集文件完整、内部身份/类型/覆盖/矩阵语义一致；`FULL_EVIDENCE_VERIFIED`还要求当前提供的严格C1问题、受控Context和C2运行证据能够逐项重建主边表及provenance。外部证据不可访问时，结构验证可以通过，但完整验证必须返回 `EVIDENCE_UNAVAILABLE` 和非零退出码。两层验证均不自动授予L3；C3-1样本固定为 `NOT_GRANTED_IN_C3_1`。

## 6. 状态与缺失规则

`final_status` 枚举：

- `SUCCESS`：可信成功终态、有效路径与代价、完整L2闭环。
- `NO_VALID_PATH`：规划器可信报告无路径；不是理论不可达。
- `TIMEOUT`：查询期限到达；不得改写为不可达。
- `ACTION_FAILED`：Goal拒绝、ABORTED或明确规划失败（保留原始码）。
- `CANCELED`：可信取消终态，无成功代价。
- `INVALID_RESULT`：Path/frame/数值/端点/下界或代价合同失败。
- `CLEANUP_UNCONFIRMED`：Action清理未确认，安全阻断。
- `BASELINE_MISMATCH`：查询前、后变化或恢复不满足H0合同。
- `NOT_QUERIED`：批次在该边前安全停止或未获执行授权。
- `NOT_APPLICABLE`：仅用于矩阵结构性无效格；不得出现在M²行主表。

除 `SUCCESS` 外，`reference_cost` 均为空。`NO_VALID_PATH` 可以有 `L2_BASELINE_VERIFIED`，表示查询控制闭环有效但无有限代价；生命周期/基线失败必须为 `REFERENCE_DATA_INVALID`。失败状态不得由启发式代价补齐。

Action证据必须与现有Nav2适配器映射一致：`SUCCESS`要求原始 `SUCCEEDED + error_code 0`；`NO_VALID_PATH`要求适配结果为无路径（当前明确组合为 `ABORTED + 208`）；`TIMEOUT`要求原始超时终态、`ABORTED + 207`，或生命周期超时锁定后得到确认的取消终态；`CANCELED`要求原始取消终态；一般Planner失败及203—206端点错误只可归入 `ACTION_FAILED`。`cleanup=0 (NOT_REQUIRED)`可用于正常终态；`cleanup=3 (CONFIRMED)`还必须具有与清理态一致的超时锁定/取消终态证据；1、2、4均不是可信完成状态。无路径/超时/取消/一般失败记录的路径必须为空、点数为0，且路径长度、端点、精化代价及统一代价字段不得残留成功值。

离线证据诊断允许显式 `SYNTHETIC_TEST` fixture，但输出必须保留该等级且不授予正式资格。`FULL_EVIDENCE_VERIFIED`及数据集发布只接受来源明确为 `REAL_ROS_VERIFIED`的证据，并继续执行全部内容绑定；该标签本身不替代对历史文件的完整核验。

## 7. 资格计数与L3

分母均为 `M²`：

```text
relation_accounting_complete = recorded_relations == M²
query_coverage_complete = attempted_relations == M²
all_reference_costs_valid = valid_finite_reference_cost_relations == M²
```

`recorded_relations` 包含 `NOT_QUERIED` 行；`attempted_relations` 仅含实际提交过受控Action的合法关系；`valid_finite_reference_cost_relations` 仅含 `SUCCESS + L2_QUERY_VALID + 独立复算通过`。

严格矩阵L3 `REFERENCE_DATA_VALID` 要求三项布尔值均为真，并且C1、Context、关系、Action、H0/恢复、路径/统一代价、三份CSV、manifest、文件哈希和发布原子性全部验证通过。否则保留部分数据和原因，整体资格为 `REFERENCE_DATA_INCOMPLETE` 或 `REFERENCE_DATA_INVALID`，不授予完整有限参考矩阵L3。

## 8. 科学边界

C3参考代价绑定指定受控Context。风险口径仍分为 A `ORIGINAL_FROZEN_INPUT` 与 B `CONTROLLED_INPUT_VARIANT`；本schema不修改风险公式，也不声称C1原raw Costmap等于C2基准Costmap。L3不证明规划器全局最优、在线风险模型有效或某种查询策略更优。
