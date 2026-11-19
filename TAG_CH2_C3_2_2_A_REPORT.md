# TAG_CH2-C3-2-2-A 报告

状态：`COMPLETE`（`C3_2_2_A_ACTION_EVIDENCE_INTERFACE_READY`）

## 1. 范围与身份

本阶段基于算法仓库 `ac1e1249ae6b88d3bd15bc5ee58f2d022f9d042a` 开发，未修改探索器仓库（仍为 `37db975e0ec26cba504a194b0d5dad2a22d6d012`）。本阶段未启动真实 Nav2、未执行真实 M² 调度、未生成正式参考矩阵，也未授予 L3。

ROS 构建使用已核验镜像 `autonomous-exploration-benchmark:jazzy-harmonic`（`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`）、ROS 2 Jazzy、只读源码挂载和 `/tmp` 独立工作区。Debug 编译数据库未发现 `NDEBUG`。

## 2. 实际修改

- `PlannerActionExecutionResult` 保存 `observed_action_terminal`、`observed_planner_error_code` 和 `timeout_locked`；生命周期结果分别保留 Planner 原始 TIMEOUT 与客户端超时锁定后的迟到结果。
- 新增 `tag_ch2_action_evidence.hpp/.cpp`，生产 probe 与测试共用完整 Action JSON 序列化路径；保留历史 C2 字段，并输出 cleanup/cancel 证据和 JSON null 语义。
- `tag_ch2_controlled_query_probe.cpp` 支持可选的 `tag_ch2_c3_attempt_binding_v1` 查询前绑定，拒绝部分或错误类型绑定，并把 batch/relation/attempt 身份原样写入 audit；历史 C2 request 保持兼容。
- `scripts/c3/batch_attempt_contract.py` 区分 Planner `ABORTED+207` 与客户端 `timeout_locked=true`，拒绝冲突 cleanup 合同。
- 新增 `scripts/c3/c3_controlled_request_adapter.py` 及测试，固定 `query_id=planned_sequence+1`，禁止调用方覆盖 C3 身份。
- 更新 `TAG_CH2_C3_2_ATTEMPT_SCHEMA_V1.md`，记录 Action 原始证据、两种 TIMEOUT 和 C3 绑定合同。

## 3. 测试矩阵

全部为 `SYNTHETIC_TEST`，不是真实 ROS 证据。

| 项目 | 实际执行 | 结果 | 证据 |
|---|---|---|---|
| T1 SUCCESS | `test_tag_ch2_planner_action_executor` | PASS | `/tmp/tag_ch2_c3_2_2_a/debug_build_ctest.log` |
| T2 NO_VALID_PATH | 同上 | PASS | 同上 |
| T3 Planner TIMEOUT (`ABORTED+207`) | 同上 | PASS | 同上 |
| T4 客户端锁定后迟到 SUCCESS 仍为 TIMEOUT | 同上 | PASS | 同上 |
| T5 cleanup 未确认及原始字段 null | 同上 | PASS | 同上 |
| T6 cancel 请求/响应/终态证据 | 同上 | PASS | 同上 |
| T7/T8 Python TIMEOUT 与 cleanup 反例 | `scripts/c3/tests/test_batch_attempt_contract.py` | PASS | `/tmp/tag_ch2_c3_2_2_a/c3_2_2_a_python.log` |
| T9 C3 身份绑定 | `run_c3_2_2_a_checks.sh` | PASS | 同上 |
| T10 历史 C2 兼容 | 同上 | PASS | 同上 |
| T11 普通 JSON 类型/浮点保真 | 同上 | PASS | 同上 |
| T12 C++生产 JSON→Python | `test_tag_ch2_action_evidence` → `test_tag_ch2_action_evidence_python` | PASS | `/tmp/tag_ch2_c3_2_2_a/debug_build_ctest.log` |

Python 回归命令：

```bash
bash scripts/verification/run_c3_2_1_checks.sh <C1_problem_dir> <C2_context_dir>
bash scripts/verification/run_c3_2_2_a_checks.sh <C1_problem_dir> <C2_context_dir>
```

两者均实际通过，原 C3-2.1 T1–T10、C1–C12 保持 PASS。Jazzy Debug 构建随后运行 ROS adapter 全部 18 项 CTest，结果 `18/18 passed`，包括既有 executor/query contract/oracle/admission 回归及新增生产序列化测试。

## 4. C3-B 接口交接

C3-B 可直接消费 probe 输出的 C3 绑定字段、原始 Action 观察字段、最终有效状态、cleanup 和 cancel 证据。`Planner TIMEOUT` 不要求客户端 timeout lock；客户端锁定 TIMEOUT 必须具有确认清理（3）和实际终态观察。没有实际结果时原始字段为 JSON `null`，不得推测填值。

本阶段仍未验证真实 Nav2 Action 行为、真实 M² 批量调度、跨冻结预算继承或 L3 参考矩阵资格；这些属于后续阶段边界。

## 5. 交付完整性

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。新增生产序列化、C3 适配、测试、CMake 注册和检查脚本均位于本仓库，将与本报告一起显式提交；Docker、ROS 系统库、外部 C1/C2 证据和构建产物不纳入 Git，并在本报告中记录了身份和复现命令。
