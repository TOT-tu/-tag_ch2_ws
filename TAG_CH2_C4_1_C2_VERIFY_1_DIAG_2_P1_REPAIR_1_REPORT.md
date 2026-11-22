# TAG_CH2-C4-1-C2-VERIFY-1-DIAG-2-P1-REPAIR-1

## 状态与基线

`P1_REPAIR_IMPLEMENTED_AND_TESTED`

- 开发基线：`f21e68d9122d663b8dcb0e2950f19b3e4024b6a6`
- 探索器基线：`37db975e0ec26cba504a194b0d5dad2a22d6d012`
- 本阶段未启动 ROS、Docker、Nav2 或 Explorer；Action 提交数为 0，Probe 未重建。

## 两项 P1 修复

修改 `scripts/c3/c4_1_c2_verify_1_single_action.py`：

1. 新增 `build_execution_proof_from_runner()`，明确检查真实 `RunnerResult` 和 `PreboundQueryExecution` 类型，使用 `RunnerResult.returncode` 与 `observation.execution_status` 判断执行是否正常，保留 `REAL_PROBE_EXECUTION_NOT_NORMAL` 拒绝语义。
2. 正式 Proof 调用现在传入 Runner 返回的同一 `observation` 实例，而不是 `RunnerResult`。生产入口还断言返回的 `proof_observation is observation`。

未修改 `build_verified_execution_proof()`、Runner、Coordinator、Graph 门禁或 C++ Probe。

## 专项测试

新增：`scripts/c3/tests/test_c4_1_c2_verify_1_diag_2_p1_repair.py`

实际命令：

```bash
python3 -m py_compile \
  scripts/c3/c4_1_c2_verify_1_single_action.py \
  scripts/c3/tests/test_c4_1_c2_verify_1_diag_2.py \
  scripts/c3/tests/test_c4_1_c2_verify_1_diag_2_p1_repair.py

python3 scripts/c3/tests/test_c4_1_c2_verify_1_diag_2_p1_repair.py

python3 scripts/c3/tests/test_c4_1_c2_verify_1_diag_2.py \
  --evidence-root /home/robot/TAG_CH2_C4_1_C2_VERIFY_1_REAL_ACTION_20261123_01 \
  --output <new temporary directory>
```

| 测试 | 结果 | 核心断言 |
|---|---|---|
| T1 | PASS | 真实类型的 RunnerResult/Observation；Proof 接收同一 observation 实例 |
| T2 | PASS | 非零 Runner 返回码在 Proof 前拒绝 |
| T3 | PASS | 非 `NORMAL_EXIT` 状态在 Proof 前拒绝 |
| T4 | PASS | `None`/错误 observation 类型在 Proof 前拒绝 |
| T5 | PASS | Path 序列化、JSON 保存回读、类型、不可变性及失败状态回归通过 |
| T6 | PASS | 无 C++、Graph 规则、Proof 合同或原始证据修改 |

原始证据 SHA 复核保持：

- Qualification：`22f435fef456de492751b8837bfebd4d6255943d685ba3600aaa7ec289d90980`
- Audit：`b15a3df25d3c5175afceaff9a68f848d1d60cf2118c2fc09ebfc71b36d09ba0c`
- Request：`6c5c27b03999e0e75ec52799ddcd4fec2fb8472bf0f5a3180b0808fccb23e46d`

## 交付边界

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：修改后的生产入口、专项测试、小型结构化测试结果及本报告均纳入 Git；不依赖仓库外自编写运行脚本。

本阶段只证明 Python 生产结果处理路径的离线类型和控制流正确。没有执行新的真实 ROS Action，也没有生成真实 Execution Proof、L3 认证或 M² 参考矩阵。Graph Publisher UNKNOWN 问题仍未修复，下一次真实 Action 仍需另行设计、审查和授权。
