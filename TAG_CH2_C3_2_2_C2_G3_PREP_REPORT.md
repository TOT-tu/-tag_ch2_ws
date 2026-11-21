# TAG_CH2-C3-2-2-C2-G3-PREP

## 状态

`G3_PREPARED_WAITING_ACTION_AUTHORIZATION`

本阶段完成 G3 正式执行入口、身份门禁、单 Action 编排合同、失败停止机制和真实受控 ROS 零 Action 预检。未调用 `--execute-one-action`，未发送任何 Nav2 Action。

## 1. 实现范围

新增正式入口：

- `scripts/c3/c3_g3_single_real_action.py`
- `scripts/c3/run_c3_2_2_c2_g3.sh`
- `scripts/verification/check_c3_2_2_c2_g3_prep.py`
- `scripts/c3/tests/test_c3_g3_prep.py`

并修复 `scripts/verification/check_c3_2_2_c2_g2.py`：N1–N7 必须全部 `PASS` 且 `formal_verifier_rejected=true`，N2 还必须 `direct_identity_rejected=true`；任一不满足均抛出 `G2_NEGATIVE_GATE_FAILED` 并返回非零。

## 2. 模式和安全边界

默认模式为 `PREPARE_ONLY`。该模式启动同一个 `ControlledPlannerEnvironment`，依次执行 `start()`、`establish(controlled=True)`、Context/实现/H0/首关系预检和 `close()`，但不创建 C3 batch、不调用 Coordinator、不启动 probe。

`EXECUTE_ONE_ACTION` 只能由显式 `--execute-one-action` 选择。未来授权执行时：

- 要求算法与探索器工作区干净、HEAD 固定；
- 固定使用精确类型 `C3RealControlledQueryRunner`；
- 固定 `outer_timeout=90.0`；
- 新建 UUIDv4 batch；
- 固定 `coordinator.run(max_relations=1)`；
- 首关系必须为 `planned_sequence=0`、`query_id=1`；
- 不恢复旧 batch、不自动重试、不执行第二关系；
- 仅当 immutable attempt 为 `REAL_ROS_VERIFIED` 且 proof 为 `CONTROLLED_EXECUTION_VERIFIED/SOURCE_BOUND` 时，才派生真实验证状态；
- execution index 绑定 request、audit、proof、pre-query qualification、probe log、Context 和 deployment identity SHA。

## 3. 源码、构建及部署身份

- 准备阶段算法 HEAD：`d008fb97112ab6b5bd850650d0c26cf01301baec`（运行准备证据时；G3 文件尚未提交，真实 Action 禁止在此状态执行）。
- 探索器：`37db975e0ec26cba504a194b0d5dad2a22d6d012`。
- G2 probe 构建源码：`e9364aa61663fdf27c3d31c8ae003c07daaae05c`。
- 当前 HEAD 与 G2 基准之间 `src/tag_ch2_path_refinement`、`src/tag_ch2_ros_adapter` 无变化，允许复用已验证二进制。
- Docker：`autonomous-exploration-benchmark:jazzy-harmonic`。
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- 正式 probe SHA：`b18d5f54275b32b258b2fe7bbad9c5f1f24bbb4ecf1d3f2dfe7688ec54df2700`。
- Planner implementation identity：`13a78c8d127b95110f11a5825bd2c91d2cee69262cc44752275efd98d00ca3f2`。

部署入口使用 `network=none`、`ROS_LOCALHOST_ONLY=1`、`ROS_DOMAIN_ID=190`，源码/C1/G2 构建产物只读挂载，输出位于仓库外新目录。

## 4. P1–P10 验收矩阵

| 项目 | 类型 | 结果 | 证据 |
|---|---|---|---|
| P1 G2负例汇总门禁 | SYNTHETIC_TEST | PASS | 注入 N4 FAIL 后整体拒绝 |
| P2 默认模式 | SYNTHETIC_TEST | PASS | 默认 `PREPARE_ONLY` |
| P3 参数安全 | SYNTHETIC_TEST | PASS | 非法执行参数拒绝，固定上限1 |
| P4 源码/构建身份 | SYNTHETIC_TEST | PASS | Git、Docker、probe、C++ diff |
| P5 RealRunner | SYNTHETIC_TEST | PASS | 精确类型与固定参数 |
| P6 首关系 | SYNTHETIC_TEST | PASS | sequence 0、四关系 |
| P7 单关系成功 | SYNTHETIC_TEST | PASS | 1 COMMITTED、3 NOT_QUERIED、STOPPED |
| P8 异常停止 | SYNTHETIC_TEST | PASS | 第一关系失败后不执行第二关系 |
| P9 proof/attempt合同 | SYNTHETIC_TEST | PASS | proof、四文件发布、来源拒绝回归 |
| P10 真实ROS零Action | REAL_ZERO_ACTION_PREFLIGHT | PASS | 新 Context、H0、清理、无Action |

P1–P6：`p1_p6.log`；正式 Runner 回归：`p5_runner_regression.log`；P7–P8：`p7_p8.log`；P9：`p9.log`；P10：`run/preflight_result.json`、`run/run/cleanup_audit.json`、Docker inspect/state。

## 5. P10 实际结果

最终证据目录：

`/home/robot/TAG_CH2_C3_2_2_C2_G3_VERIFY_20261121_R5`

- mode：`PREPARE_ONLY`
- Context ID：`0920e0f836a0fe42e225b65ffbe6a8a1984b2bf114b56241d0043fb5b6f84b9c`
- H0：`PASS`
- batch_created：`false`
- coordinator_run_called：`false`
- controlled query audit：不存在
- ledger/attempt：不存在
- ROS cleanup：`PASS`
- Docker cleanup：`PASS`
- container exit：`0`
- `REAL_ACTION_SUBMITTED=false`
- `REAL_ROS_VERIFIED=false`
- `L3_GRANTED=false`

早期准备运行 R1 的包装脚本尾部存在字面量 `EOF`，R2 修复；后续因执行索引和清理证据增强依次重新绑定源码，最终只以 R5 作为正式准备证据。没有一次运行发送 Action。

## 6. Git运行依赖覆盖

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式运行所需 G3 Python 入口、Docker Shell 入口、准备验证器、专项测试、结构化结果和报告全部纳入本次提交。外部依赖为固定 Docker 镜像、C1 问题和 G2 构建产物，身份及路径已记录。大型 Context、构建目录和日志保留在仓库外。

## 7. 授权状态与遗留边界

真实 Action 授权状态：`NOT_AUTHORIZED`。

G3 后续真实执行必须在本提交推送并经 GPT 审查后，由用户另行明确授权。届时必须重新运行部署门禁、建立新的在线 Planner 会话和 Context，并重新取得当次 pre-query qualification。授权边界仍为一个新 batch、一条首关系、一次 `ComputePathToPose`、零自动重试。
