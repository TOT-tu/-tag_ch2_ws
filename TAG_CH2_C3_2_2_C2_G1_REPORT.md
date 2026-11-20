# TAG_CH2 C3-2.2-C2-G1 阶段报告

任务：`TAG_CH2-C3-2-2-C2-G1`

状态：`COMPLETE`（离线开发与门禁完成；不代表真实ROS执行资格）

目标状态：`C3_2_2_C2_G1_REAL_EVIDENCE_INTEGRATION_READY`

## 1. 基准与范围

- 算法仓库基准：`d664f04de2a9a1f9ce7738d995a6363c15628b77`，分支 `main`。
- 探索器只读身份：`37db975e0ec26cba504a194b0d5dad2a22d6d012`；本阶段未修改探索器。
- 固定问题：`problem_id=2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`。
- 受控Context：`reference_context_id=3cfa9830e6b410c803c083dafffee0404227ab30b5fe1edf2e3ef20fa729d1bb`。
- Jazzy镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，镜像ID
  `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- 本阶段未启动真实Planner、未发送Nav2 Action、未生成M²真实批次、未授予L3资格。

## 2. 实际修改

新增：

- `scripts/c2/controlled_execution_observation.py`：单次调用不可变执行记录。
- `scripts/c3/c3_evidence_qualification.py`：Coordinator与proof共用的Action/H0资格检查。
- `scripts/c3/tests/test_c3_real_evidence_integration.py`：G1 T1—T7专项测试。
- `scripts/verification/run_c3_2_2_c2_g1_checks.sh`：统一G1门禁。
- `TAG_CH2_C3_2_2_C2_G1_TEST_RESULT.json`：机器可读结构化结果。
- 本报告。

修改：

- `scripts/c2/planner_environment.py`
- `scripts/c3/c3_execution_proof.py`
- `scripts/c3/batch_attempt_contract.py`
- `scripts/c3/c3_batch_coordinator.py`
- `scripts/c3/c3_real_controlled_runner.py`
- `scripts/c3/tests/test_c3_real_controlled_runner.py`
- `scripts/verification/run_c3_2_2_c1_checks.sh`
- `TAG_CH2_C3_2_ATTEMPT_SCHEMA_V1.md`

未修改C++ Action执行器、受控probe、统一访问代价、ledger事件语义和探索器源码。

## 3. G1-1：真实资格验证

Prepared合同保持 `build_prepared_execution_proof()`、`validate_execution_proof()`以及
`PREPARED_ONLY + NOT_VERIFIED`不变。新增独立的
`build_verified_execution_proof()`和`validate_verified_execution_proof()`。

真实验证器联合读取并复核：严格C1问题、受控C2 Context、batch计划、原始request/audit字节、
`PreboundQueryExecution`、probe普通文件与SHA、`pre_query_qualification.json`、Planner参数与实现身份、
实例所有权、Action合同及H0双读恢复。要求 `NORMAL_EXIT`、返回码0、一次提交、参数一致、所有权
`VERIFIED`、实现 `MATCHED`。可信终态限定为SUCCESS、NO_VALID_PATH和TIMEOUT；可信失败保持
`reference_cost=null`。

Docker Context镜像身份与部署启动器提供的镜像记录必须一致；G1不把该记录单独当作独立Docker认证，
实际容器/镜像身份复核仍属于G2。

## 4. G1-2：proof与attempt绑定

历史 `SYNTHETIC_TEST` 三文件attempt保持合法。真实attempt必须增加：

```text
execution_proof_reference = execution_proof.json
execution_proof_sha256 = SHA256(原始proof字节)
```

proof反向绑定batch、attempt、relation、query、problem、Context及request/audit摘要；manifest不进入proof，
避免循环哈希。验证器实际读取固定同目录普通文件，拒绝缺失、路径替换、符号链接、未声明文件、摘要替换
和交叉身份不一致。

发布复用既有staging、逐文件fsync、不可覆盖rename和发布后SHA复核。四文件完成发布后才追加
`ATTEMPT_COMMITTED`；目录发布后ledger中断保持 `RECOVERY_REQUIRED`，不补账、不自动重试。

## 5. G1-3：Coordinator真实分支

`RunnerResult`新增向后兼容的可选 `execution_observation`。RealRunner每次调用返回独立
`PreboundQueryExecution`；`last_execution`只保留诊断兼容，不作为Coordinator的proof来源。

Coordinator顺序为：持久化request → QUERY_INTENT → Runner → 读取原始audit → 提交观察 → Action/H0门禁
→ 独立真实proof构建与复核 → 真实manifest → 四文件发布 → ledger commit。普通FakeRunner仍走三文件
`SYNTHETIC_TEST`路径；字符串、布尔值、Prepared proof或普通字典均不能选择真实分支。证据不完整时停止，
保留work目录并维持恢复语义。

## 6. G1 T1—T8验收矩阵

统一实际命令：

```bash
bash scripts/verification/run_c3_2_2_c2_g1_checks.sh \
  /home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478 \
  /home/robot/TAG_CH2_C2_3_VERIFY_20261117/run/contexts/reference_context_3cfa9830e6b410c803c083dafffee0404227ab30b5fe1edf2e3ef20fa729d1bb \
  /home/robot/TAG_CH2_C3_2_2_C2_G1_VERIFY_20261120/verification_result_delivery.json
```

退出码：`0`。

| 项目 | 实际覆盖 | 结果 |
|---|---|---|
| T1 | 历史FakeRunner三文件合成attempt | PASS |
| T2 | REAL构建、验证和发布缺少proof | PASS（拒绝） |
| T3 | proof摘要、替换文件、路径逃逸、符号链接 | PASS（拒绝） |
| T4 | attempt、Context、request/audit摘要交叉篡改 | PASS（拒绝） |
| T5 | FakeRunner字符串/布尔/字典与Prepared状态升级 | PASS（不能提升） |
| T6 | 非零退出、外层超时、配置不一致、Action/H0失败、字典记录 | PASS（拒绝） |
| T7 | 四文件不可变发布、发布后ledger中断 | PASS（RECOVERY_REQUIRED） |
| T8 | Jazzy内两次Runner调用返回不同、各自绑定的执行记录 | PASS |

关键负例实际错误包括：`REAL_ROS_VERIFIED requires execution proof`、
`execution proof SHA-256 mismatch`、`EXECUTION_SOURCE_UNVERIFIED`、
`probe execution did not exit normally`、`execution observation configuration mismatch`、
`H0_RESTORE_FAILED`。

全部测试均为 `SYNTHETIC_TEST`或测试专用执行记录；`REAL_ROS_VERIFIED=false`，
`formal_qualification=NOT_GRANTED`。

## 7. 必要回归

同一统一门禁实际执行并通过：

- C3-2.1 T1—T10、C1—C12：PASS。
- C3-2.2-A合同及跨语言身份测试：PASS。
- C3-2.2-B T1—T8、F1/F2：PASS。
- C3-2.2-C1 T1—T8：PASS。
- 当前Python语法检查：PASS。
- Jazzy容器内planner_environment/RealRunner接口与进程期限检查：PASS。

结构化证据：`TAG_CH2_C3_2_2_C2_G1_TEST_RESULT.json`，SHA-256
`4328bc30bc7b7905d667592ac7ebbc6528423d0858eae0ca476a283787aef6d1`，类型
`STRUCTURED_TEST_RESULT`。完整原始门禁日志保留在仓库外：
`/home/robot/TAG_CH2_C3_2_2_C2_G1_VERIFY_20261120/verification_result_delivery_final.log`，SHA-256
`4121e85273ef1a9e841f0714889ad8b92404237cb27b80051e992ccfe876ae1b`，类型 `ORIGINAL_LOG`。

## 8. 运行依赖Git覆盖

```text
RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS
```

正式入口、执行记录模型、C2环境适配、proof构建/验证器、attempt发布合同、Coordinator、RealRunner、
专项测试、Jazzy回归入口、schema、结构化证据及本报告均纳入本阶段Git范围。C1问题、C2 Context、Jazzy
Docker镜像和完整日志是按内容身份记录的仓库外只读输入/环境；不要求复制第三方ROS与镜像进Git。
不存在正式运行依赖但仍留在临时目录的项目自编写脚本。

## 9. 尚未验证与G2交接

```text
REAL_ACTION_SUBMITTED = false
REAL_ROS_VERIFIED = false
M2_REAL_QUERY = NOT_VERIFIED
L3 = NOT_GRANTED
```

G2仍需：

1. 构建正式C++ probe；
2. 独立核对实际Docker镜像与容器身份；
3. 核对实际Planner二进制及动态库身份；
4. 建立新的Controlled Context；
5. 查询前核对H0和实例所有权；
6. 验证正式部署入口与proof接口一致；
7. 先完成不发送真实Action的部署门禁。

本报告随 `TAG_CH2-C3-2-2-C2-G1` 提交交付；完整提交SHA和远程HEAD由最终交付回复及Git历史记录。
