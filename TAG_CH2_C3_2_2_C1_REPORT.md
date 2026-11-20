# TAG_CH2-C3-2-2-C1阶段报告

## 1. 状态、基准与范围

- 目标：`C3_2_2_C1_REAL_INTERFACE_READY`
- 算法仓库基准：`686f6da16c475169a1f8c05d5bd61447800bc459`，分支 `main`
- 探索器仓库：`37db975e0ec26cba504a194b0d5dad2a22d6d012`，未修改
- 证据等级：`SYNTHETIC_TEST`及 `STATIC_REVIEW`
- 本阶段未执行真实 `ComputePathToPose`、`NavigateToPose`或M²查询，未修改C++、探索器、C1/C2历史数据、ledger事件语义或统一代价。

## 2. C1-A：C2预绑定执行入口

`ControlledPlannerEnvironment.run_prebound_controlled_query()`接收：

```text
context_dir, request_path, audit_path, executable, plan, outer_timeout=90.0
```

入口只读取Coordinator已经持久化的request，并将原路径直接作为probe的 `request_file`；不生成、
复制、覆盖或重新编码request。执行前按以下顺序检查：

1. 严格受控C2 Context及C1源身份；
2. 当前Planner参数和受控ROS实例所有权；
3. 当前 `implementation()`与Context记录的完整实现身份及Docker镜像；
4. probe是可执行普通文件且实际SHA与Context中的二进制SHA一致；
5. C3 plan、attempt/query、冻结关系和Context/Costmap/Planner配置身份；
6. request调用前SHA。

调用后再次核对request SHA。probe参数保持 `request_file`、`audit_file`和
`baseline_costmap_file`，后者指向已验证Context原始Costmap。

默认90秒是独立外层保护；Context内部仍保留5秒server等待、15秒查询、5秒cleanup、5秒恢复及
30秒内部总期限等合同。外层结果区分 `NORMAL_EXIT`、`NONZERO_EXIT`、`OUTER_TIMEOUT`和
`PROCESS_TERMINATION_UNCONFIRMED`。超时时只进行有界进程组TERM/KILL和残留检查，不推测Action
终态或cleanup资格，不允许Coordinator继续下一条关系。

原 `run_controlled_query()`保留；仅把原请求构造原样抽取为 `_legacy_controlled_request()`，仍使用
旧 `source*100+target+1` query ID及原C2结构，超时和调用方式未改变。

## 3. C1-B：RealRunner适配

新增 `C3RealControlledQueryRunner(environment, executable, outer_timeout=90.0)`。它复用调用方已
拥有的同一个 `ControlledPlannerEnvironment`，不会启动第二套Planner。`run()`从固定
`batch/work/<attempt>/controlled_request.json`位置取得所属batch manifest，核对batch身份后调用
C2预绑定入口，并返回既有 `RunnerResult(returncode, audit_path)`。

Runner在调用前后逐字节比较request，保持probe生成的audit原始字节，不补写status、资格、attempt
或Context字段。它不生成batch/query/attempt，不写ledger、不发布attempt、不复算统一代价，也不
授予 `REAL_ROS_VERIFIED`。最近一次底层执行诊断只保存在 `last_execution`供后续proof接入使用。

## 4. C1-C：分级关系上限

`C3BatchCoordinator.run(max_relations=None)`现在支持：

- `None`或等于合法关系数：完整M²，保持 `BATCH_STOPPED + BATCH_COMPLETED`；
- 正整数1或2：按正式顺序提交指定数量后只写 `BATCH_STOPPED`；
- 0、负数、超过M²、bool及非整数：在锁、查询和ledger修改前以
  `INVALID_RELATION_LIMIT`拒绝。

部分执行结果为 `completed=false`、`recovery_required=false`、提交数等于限额，其余关系保持
`NOT_QUERIED`。停止后的同一batch仍由 `BATCH_NOT_FRESH`拒绝重新打开。两条限额下第一条H0恢复
失败会立即停止，第二条不执行；安全异常始终优先于限额。

## 5. C1-D：执行证明合同

新增 `c3_execution_proof_v1`生成及严格验证。proof绑定：

- batch、attempt、relation、query、problem和Context身份；
- request/audit原始字节SHA；
- 从当前Git仓库和固定Coordinator/Runner源码路径自行取得的Git SHA及源码SHA；
- Context中的Docker、Planner实现和配置身份；
- 实际probe文件SHA、返回码及三个运行检查boolean。

生成器不接受调用方自报Git SHA或Coordinator/Runner源码摘要。验证器重新读取当前固定来源、
Context、probe及原始request/audit字节并逐项比较，拒绝缺失、类型错误及身份冲突。

C1只允许：

```text
execution_verification_status = PREPARED_ONLY
formal_qualification = NOT_VERIFIED
```

合成proof申请真实资格会被拒绝。C3-2.2-C2首次真实查询前仍须把proof原始字节及SHA与正式attempt
建立不可变双向关联，并增加独立真实执行资格门禁；本阶段未修改正式attempt发布算法。

## 6. 测试矩阵

统一命令：

```bash
bash scripts/verification/run_c3_2_2_c1_checks.sh \
  <C1_PROBLEM> <C2_CONTEXT> TAG_CH2_C3_2_2_C1_TEST_RESULT.json
```

最终实际退出码：0。输入身份：

- problem ID：`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`
- reference Context ID：`3cfa9830e6b410c803c083dafffee0404227ab30b5fe1edf2e3ef20fa729d1bb`
- Jazzy镜像：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`

| 测试 | 实际验证 | 结果 |
|---|---|---|
| T1 | 原request路径/字节、预定audit、三参数接口、零Action；外层超时有界清理 | PASS |
| T2 | 历史C2请求结构及旧query ID不变 | PASS |
| T3 | probe SHA不匹配在进程启动前拒绝 | PASS |
| T4 | Planner配置变化在进程启动前拒绝 | PASS |
| T5 | 单关系提交后STOPPED、未COMPLETED、其余NOT_QUERIED、不可恢复执行 | PASS |
| T6 | 两关系顺序/独立attempt/正常STOPPED；首关系H0失败阻断第二条 | PASS |
| T7 | 0、负数、超M²、bool、非整数拒绝；显式完整M²兼容 | PASS |
| T8 | 合法PREPARED proof；request/audit/Context/attempt/probe/实现/真实资格负例 | PASS |

必要回归：

| 回归 | 结果 |
|---|---|
| C3-2.2-B T1—T8及F1/F2正反例 | PASS |
| C3-2.1 T1—T10、C1—C12 | PASS |
| C3-2.2-A冻结请求、身份及普通JSON合同 | PASS |
| Python语法/导入检查 | PASS |
| Jazzy环境Python接口及probe参数兼容检查 | PASS |

机器证据：`TAG_CH2_C3_2_2_C1_TEST_RESULT.json`，类型为
`STRUCTURED_TEST_RESULT`，包含命令、退出码、输入/镜像身份和全部受测文件SHA。SHA-256为
`64d0c22521fe0e3636c59a49c19e740932a4c85b210c7bc3f76ff04049dc7658`。完整门禁日志保留在仓库外
`/tmp/tag_ch2_c3_2_2_c1_gate_final.log`，SHA-256为
`7420be40e0b38556639c2232eb174bdf63f7c9ef38ea2b9a1a10138ef6d15c17`，类型为
`ORIGINAL_LOG`；本任务未授权将完整日志提交Git。

## 7. Skill使用情况

```text
SKILL_SOURCE_PATH = /home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md
SKILL_ACTIVE_PATH = /home/robot/.agents/skills/tag-ch2-delivery/SKILL.md
SKILL_SHA256 = 38d4aebeac4ee1e1fcc9053b96c0de72e3f4f7faa9316c76f7a2e38b4952f2d1
SKILL_POLICY_MARKER_FOUND = true
SKILL_CONTENT_MATCH = true
```

活动路径是指向仓库规范源的符号链接，本次实际完整读取并使用了包含
`TAG_CH2_DELIVERY_EVIDENCE_POLICY_V1`的新版Skill。

## 8. 运行依赖Git覆盖

```text
RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS
```

正式入口为 `scripts/verification/run_c3_2_2_c1_checks.sh`，其C2预绑定实现、C3 Runner、Coordinator、
proof合同、专项测试、测试fixture、schema说明、结构化结果和本报告均纳入本轮提交。C1 problem和
C2 Context是按内容身份记录的仓库外只读输入；Jazzy镜像是按完整镜像ID记录的外部依赖。没有
正式流程依赖但未纳入Git的项目自编写脚本。构建产物、临时Context和完整日志不提交。

## 9. 阶段边界

```text
REAL_ACTION_SUBMITTED = false
REAL_ROS_VERIFIED = false
M2_REAL_QUERY = NOT_VERIFIED
L3 = NOT_GRANTED
STRICT_ONLINE_MAP_COHERENCE = NOT_VERIFIED
```

Jazzy测试只验证Python/Context/probe参数兼容和假进程生命周期，不启动Planner或真实probe，不授予
真实ROS证据。

## 10. C3-2.2-C2交接

首次真实ROS查询仍需：

1. 使用正式提交后的代码构建受控probe；
2. 核对当前部署Planner、probe和源码实现身份；
3. 建立与部署实现匹配的新Controlled Context；
4. 启用本阶段受控真实Runner入口；
5. 将proof原始字节/SHA与正式attempt建立不可变双向关联并设置独立资格门禁；
6. 在新batch中只执行首条合法关系；
7. 验证真实Action、Costmap、H0恢复、audit及proof完整性；
8. 有界关闭受控ROS环境。

本阶段完成后停止，不自动进入C3-2.2-C2/C3或C3-3。
