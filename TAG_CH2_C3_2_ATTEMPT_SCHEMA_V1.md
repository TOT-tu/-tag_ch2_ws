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
    execution_proof.json          # REAL_ROS_VERIFIED必需；合成记录可选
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

`attempt_manifest.json`自身不自引用SHA，至少包含批次/Context/关系身份、attempt序号、attempt ID、query ID、request/audit相对引用及SHA、`evidence_type`、`attempt_status`和失败原因。request和audit必须实际存在、摘要匹配，且双方的批次、关系、query ID一致。schema V1只允许引用同目录普通非符号链接文件 `controlled_request.json` 与 `controlled_query_audit.json`，不接受路径逃逸或任意替代引用。

正式C3 attempt还要求manifest、request和audit三者的 `attempt_sequence`、`attempt_id`完全一致；request与audit必须同时包含 `c3_attempt_binding_schema=tag_ch2_c3_attempt_binding_v1`。序号必须是非负JSON整数且不能是boolean，attempt ID必须是小写SHA-256。缺失或错误字段不得因历史C2兼容而跳过；历史C2证据继续由原C2/C3-1只读路径处理，不属于正式C3 attempt验证器的输入。

首次正式attempt固定使用该关系的 `planned_sequence` 作为 `attempt_sequence`，并使用 `planned_sequence+1` 作为C3-2.1离线 `query_id`。`QUERY_INTENT`中的attempt ID必须由所属关系及该序号规范计算，不能由调用方任意提供。manifest、request、audit和ledger必须同时绑定所属batch的 `problem_id`、`reference_context_id`、关系编号、端点和关系身份。

`evidence_type=SYNTHETIC_TEST`用于离线诊断，输出资格固定为 `NOT_GRANTED`。历史三文件合成记录继续合法；合成测试若验证四文件原子发布，只允许绑定 `PREPARED_ONLY + NOT_VERIFIED` proof。`REAL_ROS_VERIFIED`记录必须声明固定同目录普通文件 `execution_proof.json`及其原始字节SHA-256，并绑定 `CONTROLLED_EXECUTION_VERIFIED + SOURCE_BOUND` proof；缺失proof、路径替换、符号链接、摘要或身份不一致均拒绝。四文件内部自洽只完成attempt结构验证，不独立证明历史ROS执行真实。

身份计算继续使用C1 `canonical()`对浮点进行IEEE-754包装；证据文件持久化不得使用该身份专用表示。合成证据使用确定性的普通JSON编码，浮点保持JSON number。未来 `REAL_ROS_VERIFIED` attempt必须明确提供经严格JSON解析且与传入数据一致的原始request/audit字节；SHA直接对原始字节计算，发布时逐字节保存并在发布后复核，不允许通过Python字典重新序列化冒充原始证据。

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

`SUCCESS`要求未锁定超时、原始 `SUCCEEDED`、错误码0、最终状态SUCCESS、Goal已接受、终态已确认、cleanup为 `NOT_REQUIRED=0`。`NO_VALID_PATH`要求 `ABORTED+208`、未锁定超时、终态确认；不产生参考代价。Planner报告的TIMEOUT是原始 `ABORTED+207`、`timeout_locked=false`、cleanup为0；它不应被误当作客户端期限锁定。客户端锁定TIMEOUT即使迟到原始终态为 `SUCCEEDED+0`，最终状态仍是TIMEOUT且没有参考代价；若清理后有确认终态必须使用 `CONFIRMED=3`。`CANCELED`要求原始取消终态。无法可靠区分原始终态和最终状态时拒绝可信完成资格。

cleanup枚举遵循C++：0 `NOT_REQUIRED`、1 `CANCEL_PENDING_HANDLE`、2 `CANCEL_REQUESTED`、3 `CONFIRMED`、4 `UNCONFIRMED`。1、2、4不能冒充完成清理；3必须同时有超时/清理和Action终态证据。

`cancel_requested`、`cancel_response_received`和`cancel_response_accepted`必须是JSON boolean；整数、字符串和null均非法。基本因果约束为：accepted意味着received，received意味着requested。Action终态可以早于cancel响应到达，因此cleanup确认不机械要求收到或接受cancel响应。

受控Action接口将上述证据以生产JSON字段原样交给C3：`observed_action_terminal`和`observed_planner_error_code`只来自结果回调，没有结果时为JSON `null`；`timeout_locked`只表示客户端生命周期锁定；`effective_query_status`和历史 `status`表示最终有效状态；`cleanup_status`与历史 `cleanup`保持同一枚举值。生产probe与离线跨语言测试共用同一序列化函数，cancel三个字段保持实际JSON boolean，不由cleanup整数反推。C3身份在查询前扩展request，使用 `c3_attempt_binding_schema=tag_ch2_c3_attempt_binding_v1` 以及 `batch_id`、`relation_index`、`attempt_sequence`、`attempt_id`；历史C2请求不含这些字段时仍按旧路径处理，部分C3绑定则拒绝。

正式请求适配和复核必须显式提供严格C1 problem目录与已验证C2 Context目录。入口先执行C1 loader、受控Context验证及与源目录绑定的batch plan验证，再按C1 relation表逐项核对端点、yaw、frame、Planner参数、收益、启发式代价和统一代价配置，并按Context文件核对Costmap、frame、geometry及Planner配置身份。浮点冻结值使用IEEE-754 binary64精确比较；适配只允许按 `planned_sequence+1`替换历史C2 query ID。纯结构性自报身份不得获得冻结来源验证资格。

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

每条事件含连续 `event_sequence`、`batch_id`，适用时含attempt和relation身份。`BATCH_CREATED`只能作为首条事件出现一次。`QUERY_INTENT`必须先于提交观察和attempt提交；同一时间最多一个关系处于 `IN_FLIGHT`，同一attempt最多一次 `QUERY_SUBMISSION_OBSERVED`。事件追加和事件重放执行相同状态语义，均拒绝重复关系、未知或非规范attempt、错误顺序、序号断裂、未知事件和损坏尾记录。

`BATCH_STOPPED`只表示禁止后续查询，可以是正常结束或提前安全停止，不表示M²已经处理完成。停止后除满足条件的一次 `BATCH_COMPLETED`外，不允许其他业务事件。`BATCH_COMPLETED`要求已停止、无恢复事项且每条计划关系均为 `COMMITTED`；COMMITTED允许可信失败终态，不等同于路径SUCCESS。完成后不允许任何业务事件。

事件状态与路径结果状态分离：`NOT_QUERIED`、`IN_FLIGHT`、`COMMITTED`、`BLOCKED`、`RECOVERY_REQUIRED`不是Nav2结果。存在QUERY_INTENT但没有可信ATTEMPT_COMMITTED时保持 `RECOVERY_REQUIRED`，不得自动改为NOT_QUERIED或自动重试。只有明确BATCH_STOPPED且无后续查询意图的剩余关系才可保持NOT_QUERIED。

attempt目录发布成功但ledger缺少匹配 `ATTEMPT_COMMITTED`时，回读结果为 `RECOVERY_REQUIRED`并列出 `orphan_published_attempt_ids`。该目录原样保留；新关系意图、自动重试和正常完成均被阻断。只有存在同batch、同关系、规范attempt ID的合法intent（正常已提交Action还要求submission观察）时才允许进入attempt发布；完全未知或来源不匹配的目录属于非法数据，不自动归入可恢复证据。

## 5. C3-2.2-B离线Coordinator边界

批次正式入口只创建新的UUIDv4 batch，不自动接管既有批次。Coordinator使用 `batch_run.lock` 的非阻塞Linux `flock`在整个调度期间保持单写入者；锁文件不删除，也不代表恢复授权。每条关系严格按 `planned_sequence`执行，工作文件位于 `work/<attempt_id>/`，request在`QUERY_INTENT`之前以普通JSON不可覆盖写入、fsync、回读、SHA及冻结来源复核。Runner只接收该request路径、预定audit路径与Context路径，不能生成新的query身份。

只有audit实际证明单次受控Action提交后才记录 `QUERY_SUBMISSION_OBSERVED`。发布前还必须验证查询前H0、允许的Costmap变化、双读H0恢复、Action/timeout/cleanup合同；SUCCESS必须具有 `L2_QUERY_VALID`及非负有限参考代价，可信NO_VALID_PATH/TIMEOUT必须具有 `L2_BASELINE_VERIFIED`且参考代价为null。`REFERENCE_DATA_INVALID`不能作为可信失败attempt提交。随后用原始request/audit字节建立manifest并调用既有不可变attempt发布。全部M²关系提交后才写入 `BATCH_STOPPED`和 `BATCH_COMPLETED`。QUERY_INTENT后的任何不确定性均停止后续调度并保持 `RECOVERY_REQUIRED`，不自动重试；发布目录存在但ledger提交缺失时也不自动补账。

普通注入式Runner证据固定为 `SYNTHETIC_TEST`。它不认证当前C3 probe的实际二进制身份，不赋予 `REAL_ROS_VERIFIED`或L3资格。任意Runner自报字符串、布尔值、普通字典或修改Prepared proof状态均不能选择真实发布分支。

## 6. C3-2.2-C1真实接口准备边界

C2预绑定入口只执行Coordinator已持久化的原始request，不重新分配query ID或重编码request。执行前必须通过严格受控Context、当前参数与ROS实例所有权、当前Planner实现和Docker镜像、实际probe普通文件及SHA、C3冻结请求与Context身份检查；执行后再次核对request SHA。外层进程期限是内部Action/cleanup期限之外的独立保护，结果区分 `NORMAL_EXIT`、`NONZERO_EXIT`、`OUTER_TIMEOUT`和 `PROCESS_TERMINATION_UNCONFIRMED`，不推测Action终态或cleanup资格。

Coordinator的 `max_relations`只允许 `None`或不超过合法关系数的正整数（boolean非法）。部分成功执行只追加 `BATCH_STOPPED`，未执行关系保持 `NOT_QUERIED`，不得追加 `BATCH_COMPLETED`或重新打开同一batch；完整M²仍使用原完成条件。任何关系的安全失败优先于执行上限并立即停止。

`c3_execution_proof_v1`将batch/attempt/关系/query、problem/Context、原始request/audit SHA、当前Git与固定Coordinator/Runner源码摘要、Docker/Planner/probe身份、probe返回码及运行检查状态绑定。Prepared生成器只产生 `PREPARED_ONLY + NOT_VERIFIED`，合成proof不得请求 `REAL_ROS_VERIFIED`。

## 7. C3-2.2-C2-G1真实proof与发布接口

受控RealRunner每次调用在 `RunnerResult.execution_observation` 中返回独立、不可变的 `PreboundQueryExecution`，不再把可覆盖的 `last_execution`作为Coordinator的proof来源。执行记录同时绑定request/audit/qualification路径、request与probe摘要、退出状态、Context、Planner配置与实现身份、Context镜像身份及部署启动器提供的镜像身份记录。`last_execution`仅保留兼容诊断用途。

独立真实proof验证器必须重新读取并联合核对严格C1问题、受控C2 Context、batch计划、原始request/audit、`pre_query_qualification.json`、probe文件及当次执行记录；要求正常退出且返回码0、一次提交、参数匹配、实例所有权VERIFIED、实现MATCHED、Action合同及H0双读恢复通过。可信结果仅为SUCCESS、NO_VALID_PATH和TIMEOUT；可信失败的参考代价为null。部署镜像记录必须与Context匹配，但G1不把该记录单独视为Docker真实身份认证，独立容器/镜像核查留给G2。

真实manifest固定增加 `execution_proof_reference=execution_proof.json` 和原始proof摘要。proof反向绑定batch、attempt、关系、query、problem、Context及request/audit摘要；proof不保存manifest摘要，避免循环哈希。发布继续复用既有同文件系统staging、逐文件fsync、不可覆盖rename、父目录fsync和发布后摘要复核；四文件完整发布后才追加 `ATTEMPT_COMMITTED`。目录发布后ledger失败仍为 `RECOVERY_REQUIRED`，不得自动补账或重试。

Coordinator保持合成三文件路径不变。仅项目受控RealRunner返回的当次强类型执行记录，在原Action/H0门禁之后通过独立真实proof构建和复核，才进入四文件 `REAL_ROS_VERIFIED`发布路径。G1离线测试不产生真实正例、不提交Action、不授予真实ROS或L3资格。
