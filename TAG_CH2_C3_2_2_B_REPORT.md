# TAG_CH2-C3-2-2-B 报告

状态：`COMPLETE`（`C3_2_2_B_OFFLINE_COORDINATOR_READY`）

## 1. 开发基准与修改范围

算法仓库基准：`5f6a078214b77b2bbb6ed302527963e68fb3b1b3`。探索器仓库保持 `37db975e0ec26cba504a194b0d5dad2a22d6d012`且未修改。

本阶段新增：

- `scripts/c3/c3_batch_coordinator.py`
- `scripts/c3/tests/test_c3_batch_coordinator.py`
- `scripts/verification/run_c3_2_2_b_checks.sh`
- 本报告

最小补充：

- `scripts/c3/c3_controlled_request_adapter.py`
- `TAG_CH2_C3_2_ATTEMPT_SCHEMA_V1.md`

未修改C++、ROS/Nav2适配器、C1/C2历史数据、C3-1参考矩阵、attempt身份算法、ledger状态机、原子发布机制或探索器。

## 2. B1—B4实现

### B1：单写入者Coordinator

`C3BatchCoordinator.create_new()`使用既有 `create_batch_plan()`和 `publish_batch()`创建新的UUIDv4批次，不覆盖同名目标。`run()`在 `batch_<id>/batch_run.lock` 上使用 `fcntl.flock(LOCK_EX | LOCK_NB)`；锁文件以 `O_NOFOLLOW`打开、必须是普通文件、文件描述符覆盖整个调度周期，退出时只解锁而不删除文件。批次必须只有 `BATCH_CREATED`初始事件；已停止、完成、在途、恢复中或已有提交的批次均拒绝自动继续。

### B2：冻结request构造与持久化

`build_frozen_controlled_request()`从严格C1/C2来源生成C2形状的执行字段，再由 `adapt_controlled_request()`绑定batch/relation/attempt/query身份。工作目录固定为 `work/<attempt_id>/`，使用不可覆盖mkdir。request以普通JSON写入 `controlled_request.json`，随后执行文件fsync、目录fsync、逐字节回读、SHA和 `validate_c3_bound_request()`冻结复核。测试缝位于QUERY_INTENT之前；生产路径不修改request。

### B3：Runner及不可变attempt集成

注入接口为：

```python
runner.run(request_path, audit_path, context_dir) -> RunnerResult
```

Coordinator在Runner前重新核对C1/C2来源、request SHA、唯一在途关系和未停止状态。Runner结束后再次核对request，严格解析原始audit；只有audit实际证明 `submission_count=1`、`CONTROLLED_REFERENCE`和`SUBMITTED`才记录 `QUERY_SUBMISSION_OBSERVED`。即使Runner返回非零，只要原始audit确实证明提交，该事实仍先被保留。

安全门禁检查：audit PASS、查询前H0、允许的Costmap变化、changed count/index一致、NavFn单起点栅格证据、双读H0恢复、允许的SUCCESS/NO_VALID_PATH/TIMEOUT、L2 validity、成功有限参考代价及失败结果null参考代价。随后复用 `build_attempt_manifest()`、`validate_attempt_contract()`和 `publish_attempt()`，传入原始request/audit字节并强制 `SYNTHETIC_TEST`。Coordinator不重复写 `ATTEMPT_COMMITTED`。

### B4：完成与异常停止

全部M²关系提交后才依次写入 `BATCH_STOPPED`、`BATCH_COMPLETED`并调用 `validate_batch()`。QUERY_INTENT前失败会停止批次而不运行Runner；QUERY_INTENT后Runner、audit、cleanup、恢复、身份或发布失败会禁止后续关系、保留work和原始证据、尽可能写入停止事件，并保持 `RECOVERY_REQUIRED`。attempt目录已发布但ledger提交失败时不删除、不补账、不重试。

## 3. 实际状态流程

```text
严格C1/C2加载与batch创建
  -> flock单写入者
  -> planned_sequence顺序
  -> request普通JSON不可覆盖持久化/fsync/回读
  -> QUERY_INTENT
  -> pre-run身份、SHA、ledger门禁
  -> 注入式Runner
  -> 原始audit解析与submission观察
  -> H0/Costmap/Action证据门禁
  -> 原始字节manifest
  -> 不可变attempt发布及ledger提交
  -> 逐attempt validate_batch
  -> 全M²后STOPPED/COMPLETED
```

`replay_events()`对开放intent会保守报告恢复状态；Coordinator只在持有批次锁的同一次受控调用内，依据精确attempt/relation身份和唯一IN_FLIGHT关系允许该短暂状态。重新打开批次仍按 `RECOVERY_REQUIRED`处理。

## 4. 原始证据保真

Runner只能读取已持久化request路径，不能提供另一个query ID。Coordinator在Runner前后检查同一文件SHA，并把工作目录中的原始request/audit字节直接传给manifest构建与attempt发布。T1验证work request与正式attempt request逐字节一致、SHA一致，业务浮点保持普通JSON。原始audit不补写、不重新序列化替换。

## 5. T1—T8验收

统一入口：

```bash
bash scripts/verification/run_c3_2_2_b_checks.sh <C1_problem_dir> <C2_context_dir>
```

证据：`/tmp/tag_ch2_c3_2_2_b/full_gate_final.log`。

| 测试 | 实际结果 | 核心证据 |
|---|---|---|
| T1 完整M² | PASS | `0→1,0→2,1→2,2→1`依序执行；4个唯一attempt/query；4个提交；COMPLETED |
| T2 SUCCESS/NO_VALID_PATH混合 | PASS | NO_VALID_PATH提交且参考代价null；额外验证Planner TIMEOUT可信提交且代价null |
| T3 双进程锁竞争 | PASS | 两个真实进程结果为一个PASS、一个`BATCH_LOCK_BUSY` |
| T4 request篡改 | PASS | start.x在QUERY_INTENT前篡改；`REQUEST_SHA_CHANGED`；Runner 0次；无attempt |
| T5 H0恢复失败 | PASS | `H0_RESTORE_FAILED`；仅当前关系运行；后续未执行；RECOVERY_REQUIRED |
| T6 cleanup/终态缺失 | PASS | `ATTEMPT_CONTRACT_INVALID`；无可信attempt；RECOVERY_REQUIRED |
| T7 intent后Runner中断 | PASS | intent/work保留；RECOVERY_REQUIRED；重新打开拒绝；无自动重试 |
| T8 发布后ledger失败 | PASS | attempt目录保留为orphan；RECOVERY_REQUIRED；停止无法伪造 |

所有FakeRunner证据均为 `SYNTHETIC_TEST`，没有获得真实ROS或L3资格。测试临时批次位于系统临时目录，测试结束后清除，不纳入Git。

## 6. 必要回归

同一正式入口继续实际执行并通过：

- C3-2.1：T1–T10、C1–C12全部PASS；
- C3-2.2-A：F1冻结正反例、F2身份反例、T9–T11全部PASS；
- Python语法与导入检查PASS。

仓库不存在C3-2.2-B对应的 `scripts/verification/stages/<stage>.json`，因此未虚构统一stage ID。本阶段只修改Python与文档，未运行无关ROS构建或真实ROS实验。

## 7. C2 Context与C3-2.2-C交接

历史C2 Context仅用于离线验证固定问题、冻结request和Context合同。它记录的实现身份包含当时二进制与控制脚本摘要；C3 probe已有后续修改，因此历史Context不能自动认证当前部署实现。

C3-2.2-C至少需要提供一个真实Runner适配：调用现有C2受控查询入口，使用Coordinator传入的request/audit路径且不重建身份；在实际部署中核对或重新建立与当前C3 probe实现一致的受控Context；绑定正式batch ID与该Context ID；返回真实Action、Costmap变化和H0恢复audit。届时必须重新验证实现身份，不能修改历史Context摘要或把本轮FakeRunner证据提升为真实证据。

## 8. 证据等级与Git覆盖

```text
evidence_type = SYNTHETIC_TEST
REAL_ROS_VERIFIED = false
M2_REAL_QUERY = NOT_VERIFIED
L3 = NOT_GRANTED
STRICT_ONLINE_MAP_COHERENCE = NOT_VERIFIED
```

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口、Coordinator、FakeRunner专项测试、检查脚本、adapter补充和schema文档均纳入本提交。仓库外仅保留已记录路径和身份的C1/C2冻结输入及 `/tmp`测试日志；没有正式流程依赖但未纳入Git的自编写脚本。最终提交SHA以包含本报告的提交及交付回复为准。
