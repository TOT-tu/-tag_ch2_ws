# TAG_CH2-D-Fix-3.3-B 报告

## 验收结论

本阶段功能、B1—B5专项测试、Jazzy Debug门禁及D-Fix-3.3-A回归均已通过。证据类型为`SYNTHETIC_TEST`；未启动bookstore或真实Nav2，真实多边跨冻结能力仍为`NOT_VERIFIED`。

## 重冻结接口与线程架构

`DecisionOracle`的重冻结接口现在接收原决策周期的绝对steady-clock期限，并返回结构化`RefreezeAcquireResult`。获取状态包括`ACQUIRED`、`NO_NEW_FORMAL_BATCH`、`INVALID_JOINT_SNAPSHOT`、`INSUFFICIENT_CANDIDATES`、`DEADLINE_EXPIRED`、`STOPPED`及安全门禁状态。决策合同接受新冻结后，必须再调用`activate_refreeze()`；身份、currency、期限、Stop及Action清理任一检查失败都不会切换当前冻结。

真实Oracle保留`initial_bundle`作为初始审计输入，运行时维护唯一`active_bundle`和至多一个`pending_bundle`：

```text
active freeze硬失效
  → 有界等待新正式候选及地图
  → 构建pending bundle
  → refreeze_decision接受
  → activate_refreeze复核
  → active = pending
```

决策线程使用`condition_variable::wait_until()`等待新候选、地图、Stop或shutdown，不忙等；地图与候选的不可变输入复制后，在数据锁外执行联合快照和走廊风险构建。ROS线程继续独占`PlannerActionExecutor`驱动，没有增加订阅或Action客户端。

## 正式候选、地图与时间

重冻结仅从`FrontierBatchStore`读取严格更新的正式session/batch，并复用：

- `MapSnapshotStore::capture()`；
- `build_joint_decision_snapshot()`；
- `build_ros_frozen_decision_bundle()`；
- `observe_ros_decision_currency()`。

地图捕获使用ROS线程保存的最新仿真时间；steady clock只用于周期期限和等待。新冻结保持原`run_id`、`decision_id`与`K_eff`，生成新的freeze、joint snapshot、candidate pool snapshot及map snapshot身份。候选不足、无新正式批次、无效批次、时间不匹配及期限耗尽均安全失败。严格地图关联继续为`NOT_VERIFIED`。

## 预算与冻结隔离

同一`DecisionContext`跨冻结保留：

- `submitted_q`、`dp_solver_count`、`baseline_dp_count`；
- `phase1_used`、`phase1_limit`；
- `refreeze_count`和原`cycle_deadline`。

`refreeze_decision()`仍创建新的`FrozenDecisionContext`，因此`C_lower`、`C_work`、`matrix_revision`、edge state、attempted及admitted不会继承。DP缓存仍由既有包含freeze身份的键隔离。未修改DP数学模型、查询排序、风险、统一代价或Admission规则。

`CLEANUP_UNCONFIRMED`会建立持续安全门禁：不允许激活pending冻结或提交后续Action。旧Action迟到结果保留旧身份，不能进入新冻结Admission。

## 审计

`DecisionResult`新增`refreeze_trace`，记录新旧freeze、session/batch、触发阶段、获取/激活结果、查询/DP/第一阶段计数前后值及steady时间。生产审计JSON保留原`freeze_identity`并明确其角色为初始冻结，同时输出`final_freeze_identity`和`refreeze_trace`。

生产与测试共用`write_refreeze_trace_json()`。`test_tag_ch2_refreeze_trace_json`使用Python标准库`json.load`验证成功/失败记录、整数、字符串和`null`语义。

## B1—B5专项矩阵

统一测试程序：`test_tag_ch2_real_refreeze`

结构化证据：

`/tmp/tag_ch2_verification/dfix_3_3_b/20261113T151820Z-138844/build/tag_ch2_ros_adapter/tag_ch2_dfix_3_3_b_cases.json`

| 用例 | 结果 | 关键实际证据 |
|---|---|---|
| B1 合法重冻结 | PASS | freeze `1→2`，batch `1→2`，新joint/pool/map身份，1次提交仅使用freeze 2，最大在途1 |
| B2 代价与attempted隔离 | PASS | 同一关系可在freeze 2重新查询；两冻结各自matrix revision从1开始，旧在线代价未作为新`cost_before` |
| B3 预算与期限继承 | PASS | 重冻结前后`submitted_q 2→2`、`dp 1→1`、`phase1 2→2`；最终提交3、DP计数4、refreeze计数1，第二次请求为`MAX_REFREEZES_REACHED` |
| B4 有界失败 | PASS | `NO_NEW_FORMAL_BATCH`、无效正式批次、`INSUFFICIENT_CANDIDATES`、时间不匹配、已过期限；错误身份和非CURRENT pending均拒绝激活 |
| B5 线程/Stop/Action | PASS | 最大在途1；活动Action及`CLEANUP_UNCONFIRMED`阻止激活；Stop唤醒等待；迟到旧结果保持freeze 1身份且无第二Action |

测试同步使用条件变量、future状态和受控ROS pump，没有用固定sleep制造数据到达顺序。

## Jazzy Debug门禁与回归

正式命令：

```bash
bash scripts/verification/verify_stage.sh --stage dfix_3_3_b
bash scripts/verification/verify_stage.sh --stage dfix_3_3_a
```

最终结果：

- `dfix_3_3_b`：PASS，强制CTest 10/10，B1—B5 5/5；
- `dfix_3_3_a`：PASS，强制CTest 8/8，结构化案例10/10；
- `CMAKE_BUILD_TYPE=Debug`；实际compile commands未定义`NDEBUG`；
- 门禁前后内容指纹一致；
- Python优化级别为0。

机器报告：

- `/tmp/tag_ch2_verification/dfix_3_3_b/20261113T151820Z-138844/verification_result.json`
- `/tmp/tag_ch2_verification/dfix_3_3_a/20261113T152009Z-138843/verification_result.json`

另外使用实际ROS Launch入口，以`enable_real_query=false`、`max_refreezes=1`、`prepare_timeout_s=0.2`启动。参数声明成功，准备超时后有界退出，Action提交为0，完整审计JSON通过`json.load`。

## 修改文件

- `src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp`
- `src/tag_ch2_path_refinement/src/tag_ch2_decision_cycle.cpp`
- `src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp`
- `src/tag_ch2_ros_adapter/src/tag_ch2_real_decision_oracle.cpp`
- `src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_real_decision_probe_support.hpp`
- `src/tag_ch2_ros_adapter/src/tag_ch2_real_decision_probe.cpp`
- `src/tag_ch2_ros_adapter/launch/tag_ch2_real_decision_probe.launch.py`
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_real_refreeze.cpp`
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_real_decision_probe_support.cpp`
- `src/tag_ch2_ros_adapter/test/check_refreeze_trace_json.py`
- `src/tag_ch2_ros_adapter/CMakeLists.txt`
- `scripts/verification/stages/dfix_3_3_b.json`
- `TAG_CH2_OPEN_ISSUES.md`
- 本报告

## 未验证边界

- 未执行真实bookstore、多边Nav2或真实跨冻结Action闭环；
- 严格候选—双地图—Nav2地图同源认证仍为`NOT_VERIFIED`；
- OI-05和OI-09保持OPEN；
- 本阶段不进入D-Fix-3.3-C。

Git完整提交SHA、推送状态及最终工作区状态见正式交付回复。
