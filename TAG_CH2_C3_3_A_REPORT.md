# TAG_CH2-C3-3-A 阶段报告

## 1. 正式结论

状态：`C3_3_A_FORMAL_BATCH_COST_RECOMPUTED`。

本阶段以算法仓库基准 `9a72ff5011f0006cd5c9f0f50024e968254f1ca2` 和指定真实 Batch 为只读输入，完成 C1/C2 来源绑定、四份不可变 Attempt 与 Execution Proof 离线复核、四条路径的几何及统一访问代价独立复算，以及 T1—T13 专项测试。没有启动 ROS、Planner 或 Nav2 Action，没有修改历史证据，没有生成正式参考矩阵，也没有授予 L3。

正式身份：

- Problem：`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`
- Context：`0920e0f836a0fe42e225b65ffbe6a8a1984b2bf114b56241d0043fb5b6f84b9c`
- Batch：`d77dd6dc-a5e3-4039-9ef8-f6d40c31f076`
- 历史执行源码：`b5652490787fffc110811031a4e97b86069ad2e6`
- Probe：`b18d5f54275b32b258b2fe7bbad9c5f1f24bbb4ecf1d3f2dfe7688ec54df2700`

## 2. 实现与来源绑定

新增 `scripts/c3/c3_formal_batch_cost.py`，严格复用：

- `read_c1_problem()`及结束时的 source fence；
- `reference_context.validate_context(..., controlled=True)`；
- `validate_batch_plan()`、`validate_batch()`及其内部 Ledger replay；
- `validate_c3_bound_request()`；
- `validate_safety_evidence()`；
- `reference_data.independent_path_cost()`。

验证器固定使用命令行指定 Batch，不搜索其他历史 Batch。它检查四份 Attempt 的 Request/Audit/Proof 原始字节摘要、工作目录资格文件及 probe 日志摘要，使用历史 Git 对象复算 Coordinator 与 RealRunner 源码摘要，并交叉核对 Deployment、Context、Probe、资格记录和诊断摘要。历史在线事实仅按已保存证据复核；没有构造虚假的 `PreboundQueryExecution`，也不声称离线验证能够证明未记录的历史外部行为。

新增正式入口 `scripts/verification/check_c3_3_a.py`，输出 `c3_3_a_independent_cost_result.json`。输入证据在一次验证开始与结束时建立51个关键文件的SHA-256围栏，围栏身份为 `9322090332464a3ad387a3597e2519c57d4f77f9f3157786f9d39314773919ef`，前后相同。

## 3. 独立代价复算

复算只使用 Request 起终点/收益、Audit 原始 XY 路径和 C1 冻结配置。Audit 已保存的长度和参考代价仅作为复算后的比较对象。容差为 `abs_tol=1e-9`、`rel_tol=1e-9`。

| 关系 | 原Audit参考代价 | 独立复算 | 绝对差异 | 结果 |
|---|---:|---:|---:|---|
| 0→1 | 2.9872943066643423 | 2.987294306664342 | 4.440892098500626e-16 | PASS |
| 0→2 | 5.353847585208585 | 5.353847585208587 | 2.6645352591003757e-15 | PASS |
| 1→2 | 1.0810820105672772 | 1.081082010567277 | 2.220446049250313e-16 | PASS |
| 2→1 | 1.0127633952712003 | 1.0127633952712003 | 0 | PASS |

四条关系均为 `SUCCESS` / `L2_QUERY_VALID`，路径点数分别为119、212、40、37。可信 `NO_VALID_PATH` 与 `TIMEOUT` 的 null 代价语义由明确的 `SYNTHETIC_TEST` fixture 验证，没有用于替代真实 Batch。

## 4. F0 Docker清理门禁

`scripts/verification/check_c3_2_2_c3.py`现在必须读取并核对：

- `container_cleanup_status.txt = PASS`；
- `container_id.txt`、`container_exit_code.txt`；
- `container_state.json`中的容器ID和退出码；
- `deployment_identity.json`中的对应记录。

Docker守护进程可用时，验证器进一步只读检查原容器是否仍存在；不可查询时输出 `NOT_CHECKED`，不再伪称独立观察。正式证据正例重新验证 PASS；宿主现场结果为 `REMOVAL_INDEPENDENTLY_OBSERVED`。清理状态缺失、状态FAIL和退出码不一致三个负例均被拒绝。

## 5. T1—T13验收矩阵

| 测试 | 实际断言 | 结果 |
|---|---|---|
| T1 | 指定真实四关系 Batch、来源及四条独立代价 | PASS |
| T2 | 路径XY篡改由SHA拒绝，直接数值层也独立拒绝 | PASS |
| T3 | Audit代价篡改由SHA拒绝，复算比较层也独立拒绝 | PASS |
| T4 | 正式冻结请求验证拒绝起终点和收益篡改 | PASS |
| T5 | Batch Context身份篡改拒绝 | PASS |
| T6 | Proof/资格SHA篡改拒绝 | PASS |
| T7 | 删除Attempt后Ledger/M²覆盖拒绝 | PASS |
| T8 | 复制Attempt/orphan及关系复用拒绝 | PASS |
| T9 | SUCCESS与Planner错误码矛盾由生产Action合同拒绝 | PASS |
| T10 | 可信NO_VALID_PATH/TIMEOUT保留状态且代价为null | PASS |
| T11 | 文件缺失及符号链接拒绝 | PASS |
| T12 | Docker清理缺失/失败/退出不一致拒绝 | PASS |
| T13 | C3-1完整历史门禁及C++/Python黄金一致性 | PASS |

主要实际命令：

```bash
python3 scripts/verification/check_c3_3_a.py \
  --problem <C1> --context <C2_CONTEXT> --evidence-root <REAL_EVIDENCE> \
  --batch-id d77dd6dc-a5e3-4039-9ef8-f6d40c31f076 \
  --algorithm-repo /repo --probe <PROBE> --output <RESULT>

python3 scripts/c3/tests/test_c3_formal_batch_cost.py \
  --problem <C1> --context <C2_CONTEXT> --context-id <CONTEXT_ID> \
  --evidence <REAL_EVIDENCE> --batch-id <BATCH_ID> \
  --algorithm-repo /repo --probe <PROBE> \
  --verification-sha 9a72ff5011f0006cd5c9f0f50024e968254f1ca2 \
  --t13-log <CURRENT_C3_1_GATE_LOG>

bash scripts/verification/run_c3_1_checks.sh <C1> <C3_1_CONTEXT> \
  <C3_1_EVIDENCE> <DEBUG_GOLDEN_BINARY>
```

T13在原先冻结矩阵身份的宿主 Python 3.10 环境执行。Jazzy容器的Python 3.12会改变旧C3-1规范浮点身份，因此未弱化或改写黄金值来适配错误环境。Debug黄金目标已重新构建并由完整C3-1门禁实际调用；实际目标编译参数为 `-g -Wall -Wextra -Wpedantic -std=c++17`，未定义 `NDEBUG`，对应CTest为1/1 PASS。

## 6. 证据、边界与交付完整性

仓库外证据目录：`/home/robot/TAG_CH2_C3_3_A_VERIFY_20261121`。

关键文件：

- `c3_3_a_independent_cost_result.json`：`e556171b868c09447393937b39c9d3fd4598f9d89fe179dc62db3d8346ca11e2`
- `t1_t13.log`：`e5a36d583e58643139971cc7a76c7f3260637d90fa4d25666e8a1fc789294958`
- `t13_c3_1_regression.log`：`91aa265dadd2582fda362bdbe589e982b0e3c912c7b36fd62d334ea0bce7a572`
- `c3_2_2_c3_revalidation.json`：`d3159dc9740c4b9ee9606e728fd7c195258a8b3dfeebde517e8cfe87ebb5db16`
- `docker_live_cleanup_check.json`：`8904209eb07d2fcdc1793f2599639c41251c8c2fb59097c0b8c4402b6d9a6e74`

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口、复算模块、负例测试、F0验证器修改、结构化测试摘要和本报告均纳入本次Git提交；复用的C1/C2/C3合同模块已由Git跟踪。仓库外仅保留只读原始真实证据、已记录身份的Probe、临时Debug构建及大型日志，不存在仅位于仓库外的自编写正式运行脚本。

本阶段输出是C3-3-B可重新核查的离线模型，不是正式参考矩阵。`formal_reference_matrix_generated=false`，`l3_granted=false`。C3-3-B仍须重新核对正式来源，不能只信任本结果中的PASS标签。

Git正式提交与远程HEAD以本报告所在提交及最终交付回复为准。探索器仓库未修改。
