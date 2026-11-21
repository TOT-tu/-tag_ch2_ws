# TAG_CH2 C3-2.2-C2-G3-RECOVERY-FIX-1 报告

## 状态

`G3_SINGLE_REAL_ACTION_VERIFIED`

## 修复

1. `run_c3_2_2_c2_g3.sh`向正式容器精确传递`safe.directory=/workspace/tag_ch2_ws`，不使用通配符，也不修改宿主机或仓库Git配置。
2. `c3_g3_single_real_action.py`在创建batch及启动ROS前直接调用正式`c3_execution_proof._source_identity()`，并核对算法HEAD、Coordinator摘要和RealRunner摘要。失败统一为`PROOF_SOURCE_IDENTITY_PREFLIGHT_FAILED`。
3. 新增只读状态汇总，联合使用Ledger、原始audit、正式Attempt和Execution Proof区分Action提交、Attempt提交及真实资格；无法确认的Action提交状态为`NOT_VERIFIED`，汇总异常不会覆盖原始执行异常。
4. 真实复测暴露出宿主用户不能改写容器root所有的证据索引。新增`finalize_g3_deployment.py`，在相同固定镜像、无网络的后处理容器内绑定deployment身份。它只更新batch外的部署索引，不修改不可变Attempt。

核心Execution Proof、Coordinator、RealRunner和batch合同未修改。C++源码及正式probe未修改，因此没有重复ROS工作区构建。

## 测试

| 检查 | 结果 | 证据 |
|---|---|---|
| Python语法及Shell语法 | PASS | 本任务执行日志 |
| 正式`_source_identity()` Docker正例 | PASS | `offline/recovery_fix_latest.log`及零Action预检 |
| Git身份不可读负例，batch/Action前阻断 | PASS | 隔离Docker命令，无真实Action |
| 已提交Action但无Attempt的恢复状态 | PASS | `test_c3_g3_recovery_fix.py` |
| 提交状态歧义为`NOT_VERIFIED` | PASS | `test_c3_g3_recovery_fix.py` |
| 正式四文件成功状态汇总 | PASS | `test_c3_g3_recovery_fix.py`，调用正式Proof与Attempt合同 |
| G3 P1-P6 | PASS | `offline/g3_prep.log` |
| 单关系及有限关系边界T5-T7 | PASS | `offline/affected_regressions_remaining.log` |
| G1 Proof合同T1-T8 | PASS | `offline/affected_regressions_remaining.log` |
| RealRunner回归 | PASS | `offline/real_controlled_runner.log` |
| Coordinator必要回归 | PASS | `offline/batch_coordinator.log` |
| 旧失败batch 11项摘要逐字节复核 | PASS | `first_failure_inventory.json` |
| 最终零Action预检 | PASS | `prepare_after_finalize_fix` |

日志根目录：

```text
/home/robot/TAG_CH2_C3_2_2_C2_G3_RECOVERY_FIX_1_VERIFY_20261121
```

测试过程中两次命令环境问题均已纠正并重跑：G3 P4需要宿主Docker CLI；RealRunner需要保留ROS source设置的`PYTHONPATH`。这两项不是产品源码失败，最终对应回归均PASS。

## 真实复测

### 复测1：核心闭环成功、启动器后处理失败

- 执行源码：`30ccbdcea5f140566241bbdbc9eb5ea8fd146f8f`
- batch：`f745baec-2252-4674-98bc-eed7c51fad7e`
- 结果：Action、Proof、四文件Attempt、Ledger和H0均成功，1个`COMMITTED`、3个`NOT_QUERIED`、`RECOVERY_REQUIRED=false`。
- 后处理缺陷：宿主Python改写root所有的`execution_evidence_index.json`时出现`PermissionError`。原始运行证据完整保留在`real_action_after_fix`，没有重用该batch。

确认Action终态、ROS清理和Docker容器清理后，针对该明确软件缺陷完成修复、测试、提交，再以新batch复测。

### 复测2：最终有效闭环

- 执行源码（`EXECUTION_SOURCE_SHA`）：`4f351c39b376e56cd9610935f4a610ff576b184a`
- batch：`8aa33839-9687-4489-8705-44c6ced05c7f`
- Attempt：`94464dadeaa9147965ecafbed6a366c897d0f021c1b0b3be59aa66e9ce62028a`
- 关系：`0 -> 1`，`query_id=1`，提交次数1；未执行第二条关系。
- Action：`SUCCEEDED`，119个路径点，`L2_QUERY_VALID`，参考代价`2.9872943066643423`。
- H0：查询后两次读取均与基准一致。
- Proof：`CONTROLLED_EXECUTION_VERIFIED`、`SOURCE_BOUND`。
- Attempt：四文件不可变证据，`REAL_ROS_VERIFIED`，Ledger含`ATTEMPT_COMMITTED`。
- batch：1个`COMMITTED`、3个`NOT_QUERIED`、`BATCH_STOPPED=true`、`BATCH_COMPLETED=false`、`RECOVERY_REQUIRED=false`。
- 资源：ROS清理PASS，Docker退出码0且清理PASS，未发现遗留Planner、probe或G3容器。
- 原始证据：`/home/robot/TAG_CH2_C3_2_2_C2_G3_RECOVERY_FIX_1_VERIFY_20261121/real_action_final`。

正式摘要见`TAG_CH2_C3_2_2_C2_G3_RECOVERY_FIX_1_TEST_RESULT.json`。报告提交后的HEAD是`FINAL_REPORT_COMMIT_SHA`，不得替代Proof内记录的`EXECUTION_SOURCE_SHA`。

## 边界与Git完整性

本任务只验证一个新batch的第一条真实有向关系，没有恢复旧batch、执行完整M²、生成正式参考矩阵或授予L3资格。严格地图同源及其他C3能力边界未因此扩大。

```text
RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS
```

正式入口为`run_c3_2_2_c2_g3.sh`；其Python执行器、Proof预检、状态汇总、root所有证据后处理器及专项测试均已被Git跟踪并进入对应源码提交。大型ROS日志、Context、Costmap和batch原件保留在仓库外，路径、固定镜像ID、probe摘要及Git身份已记录。不存在仅位于临时目录而正式流程依赖的自编写脚本。
