# TAG_CH2-C3-2-1-CLOSEOUT-1 阶段报告

任务：`TAG_CH2-C3-2-1-CLOSEOUT-1`

状态：`COMPLETE（正式交付，等待GPT源码审查）`

验收结论：`C3_2_1_ATTEMPT_CONTRACT_CLOSED`

该结论只表示C3-2.1离线批次/attempt合同完成本轮收尾，不表示真实ROS批量查询完成，不授予L3。

## 1. 基准与修改范围

- 算法仓库基准：`ca12cb818c037a1d92960ade6f54753c52d0b651`，分支 `main`。
- 探索器：`37db975e0ec26cba504a194b0d5dad2a22d6d012`，只读未修改。
- 修改：`scripts/c3/batch_attempt_contract.py`、`scripts/c3/tests/test_batch_attempt_contract.py`、`TAG_CH2_C3_2_ATTEMPT_SCHEMA_V1.md`。
- 新增：本报告。
- 未修改C1/C2历史证据、C3-1身份/schema、C++ Action执行器、统一代价、算法决策模块、探索器或benchmark；未启动ROS/Nav2/Gazebo。

## 2. F1—F6修复

| 项目 | 原缺陷 | 修复位置与合同 | 直接证据 |
|---|---|---|---|
| F1 | STOPPED/COMPLETED后仍可追加；无单在途与重复submission门禁 | `append_event()`与`replay_events()`统一终态、单在途、首事件及submission唯一性语义 | C1、C2、C3 PASS，含保存后非法历史重放 |
| F2 | 未处理完整M²也可COMPLETED | `BATCH_COMPLETED`要求STOPPED、无恢复事项且全部关系为COMMITTED | C4的0/4及3/4反例拒绝；C5的4/4正例通过 |
| F3 | attempt来源及ledger关系绑定不完整 | `publish_attempt()`/`validate_batch()`检查batch/problem/Context/关系/端点/序号/query ID；intent使用计划序号的规范attempt ID | C6、C7 PASS |
| F4 | 已发布目录但未记ledger只报集合不一致 | 回读识别 `RECOVERY_REQUIRED` 与 `orphan_published_attempt_ids`，保留目录并阻断新查询/重试 | C8 PASS |
| F5 | cancel类型/因果及文件引用检查不全 | 三个cancel字段严格boolean；accepted⇒received⇒requested；V1引用固定且拒绝符号链接 | C9、C10 PASS |
| F6 | 证据被C1身份编码转换浮点 | 身份仍用C1 canonical；证据改用普通JSON或调用方提供的原始字节，严格解析、内容核对、SHA及发布后复核 | C11、C12 PASS |

## 3. 批次状态转换

- `BATCH_CREATED`：只允许作为第一条记录出现一次。
- `QUERY_INTENT`：batch未停止/完成、无发布未记账目录、目标关系为NOT_QUERIED、无其他IN_FLIGHT，且attempt ID必须由该关系的 `planned_sequence` 规范计算。
- `QUERY_SUBMISSION_OBSERVED`：必须存在对应IN_FLIGHT intent，同一attempt只允许一次。
- `ATTEMPT_COMMITTED`：必须有同attempt/同关系intent、submission观察及已发布正式目录。
- `BATCH_STOPPED`：禁止新业务事件，但允许保留NOT_QUERIED；它不代表正常完成。
- `BATCH_COMPLETED`：只在已STOPPED、无恢复事项且M²全部关系为COMMITTED时允许一次；完成后拒绝任何业务事件。

在线追加和离线重放使用相同状态语义。COMMITTED表示证据持久化完成，不等同于路径SUCCESS；合法NO_VALID_PATH也可计为COMMITTED。

## 4. Attempt来源和中断绑定

batch manifest是problem、Context和计划关系的根身份。attempt manifest、request、audit同时与其核对 `batch_id`、`problem_id`、`reference_context_id`、关系编号、端点、关系身份和query ID；ledger intent/commit还必须对应同一规范attempt与关系。

发布前要求合法intent及submission观察。不可覆盖目录发布后才追加commit事件；若在两者之间中断，回读状态为：

```text
PUBLISHED_WITHOUT_LEDGER_COMMIT
RECOVERY_REQUIRED
```

已发布目录不删除、不覆盖、不自动补提交、不自动重试；新关系查询和正常完成均被阻断。未知或来源不匹配的目录仍作为非法数据拒绝。

## 5. 原始证据保真

- batch/attempt身份计算继续使用C1 `canonical()`与 `encoded()`，attempt ID算法未变。
- `controlled_request.json`和`controlled_query_audit.json`不使用身份专用 `__c1_f64__`包装；合成fixture使用确定性普通JSON。
- 未来 `REAL_ROS_VERIFIED` 调用必须提供原始request/audit字节；缺少字节时拒绝。
- 原始字节先严格JSON解析并与调用数据做类型敏感的内容核对；manifest SHA直接对这些字节计算。
- 发布写入相同字节，发布后重新读取并验证SHA。
- C11确认request坐标与audit路径点保持JSON float；C12用含非规范空格的合法JSON确认发布前后字节及SHA完全相同。

## 6. 测试矩阵

实际命令：

```bash
bash scripts/verification/run_c3_2_1_checks.sh \
  /home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478 \
  /home/robot/TAG_CH2_C2_3_VERIFY_20261117/run/contexts/reference_context_3cfa9830e6b410c803c083dafffee0404227ab30b5fe1edf2e3ef20fa729d1bb
```

证据：`/tmp/tag_ch2_c3_2_1_closeout_1/specialized_gate.log`（仓库外）。证据等级：`SYNTHETIC_TEST`。

| 测试 | 验证内容 | 结果 |
|---|---|---|
| T1 | C1/C2来源与M²计划 | PASS |
| T2 | batch/attempt身份与提交 | PASS |
| T3 | 重复关系/attempt/query ID拒绝 | PASS |
| T4 | request/audit身份与SHA | PASS |
| T5 | SUCCESS/NO_VALID_PATH合同 | PASS |
| T6 | timeout lock不被迟到成功降级 | PASS |
| T7 | 不可信cleanup/终态拒绝 | PASS |
| T8 | batch/attempt不可覆盖及并发发布 | PASS |
| T9 | 中断、损坏/重复ledger识别 | PASS |
| T10 | 合成证据不提升资格 | PASS |
| C1 | STOPPED后intent，追加与重放均拒绝 | PASS |
| C2 | COMPLETED后事件，追加与重放均拒绝 | PASS |
| C3 | 单在途及重复submission拒绝 | PASS |
| C4 | 0/4与3/4关系不能COMPLETED | PASS |
| C5 | 4/4正式attempt后正常完成 | PASS |
| C6 | 跨problem/Context伪装拒绝 | PASS |
| C7 | 伪造intent ID及ledger关系错绑拒绝 | PASS |
| C8 | 发布未记账识别RECOVERY_REQUIRED并阻断 | PASS |
| C9 | cancel严格类型与因果关系 | PASS |
| C10 | 固定引用、路径逃逸及符号链接拒绝 | PASS |
| C11 | request/audit普通JSON浮点保真 | PASS |
| C12 | 原始字节/SHA保真及真实证据字节门禁 | PASS |

另执行：

```bash
python3 -m py_compile \
  scripts/c3/batch_attempt_contract.py \
  scripts/c3/tests/test_batch_attempt_contract.py
```

结果：PASS。仓库没有C3-2.1统一stage JSON，未调用不存在的stage ID；专用门禁是本轮正式入口。

## 7. 运行依赖Git覆盖

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口为 `scripts/verification/run_c3_2_1_checks.sh`；合同实现、测试、schema、入口脚本及其C1/C2项目内依赖均由Git跟踪，本轮修改文件全部显式纳入交付。仓库外仅保留已记录身份/路径的C1固定问题、C2 Context及测试日志；不存在正式流程依赖但未纳入Git的自编写脚本。外部证据可由报告中的路径和严格loader复核。

## 8. 未验证边界

- `C3-2.2`真实批量调度尚未实施。
- C++原始Action终态分离输出尚未实现。
- 本轮未运行Nav2、未提交真实Action，真实能力为 `NOT_VERIFIED`。
- 未授予L3。
- `STRICT_ONLINE_MAP_COHERENCE = NOT_VERIFIED`。

正式交付提交SHA、远程HEAD及最终工作区状态以本报告所在Git提交和最终交付回复为准；Git对象不能在自身内容中自引用其最终SHA。
