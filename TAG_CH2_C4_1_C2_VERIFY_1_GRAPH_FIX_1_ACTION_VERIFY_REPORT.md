# TAG_CH2-C4-1-C2-VERIFY-1-GRAPH-FIX-1-ACTION-VERIFY

状态：`COMPLETE`（单条真实受控参考路径查询验证完成，等待 GPT 审查）

## 身份与构建

- 源码冻结 SHA：`1be0378b78cc6438f769c4ee081dbed396efa416`
- Explorer SHA：`37db975e0ec26cba504a194b0d5dad2a22d6d012`
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- ROS：Jazzy；Debug；受影响编译数据库未定义 `NDEBUG`
- Controlled Probe：`3e3d8b1ebaccc4af01d5a2592bcfac66f2b9b25b855c086dfe550fdb10a50c4d`
- Passive Probe：`6f9c7f1943dbaf4edc8320c27192086d0086d005f6cb43211eb19a6834983645`

Jazzy 构建目录：`/home/robot/TAG_CH2_C4_1_C2_GRAPH_FIX_1_ACTION_BUILD_20261124/deployment_ws`。直接相关的 5 项 CTest 全部通过；AV-A 离线 Graph/篡改反例测试通过。

## 真实单条查询

证据目录：`/home/robot/TAG_CH2_C4_1_C2_GRAPH_FIX_1_ACTION_VERIFY_20261124`。

- Problem：`5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126`
- Context：`ce09728b84d8e5f586ade289b269b29416ecf7d91d2eb8f1cc7c69ea112629ab`
- 关系：`0→2`；`relation_index=1`；`planned_sequence=1`；`query_id=2`
- 完整 PREPARE：PASS；Passive Graph：`GRAPH_CONFIRMED`
- Passive Graph：27 次观察、1315 ms、metadata pending 1 次、`CONFIRMED_AFTER_METADATA_PENDING`
- Graph 独立复核：PASS；H0-before：PASS；H0-after：PASS；Planner ACTIVE：PASS；Graph 身份复核：PASS
- Controlled Graph：`GRAPH_CONFIRMED`，52 次观察，2587 ms，metadata pending 1 次；最终 permit 前 `GRAPH_VALID`
- Runner 调用次数：1；Action 提交次数：1；未重试
- Action：`SUBMITTED`、`CONTROLLED_REFERENCE`、Goal accepted、终态 `SUCCEEDED`、`action_terminal_confirmed=true`
- `effective_query_status=SUCCESS`；`query_validity=L2_QUERY_VALID`
- 路径点数：111；折线长度：`2.8306727630354787 m`
- 报告参考代价：`2.8370359249502677`
- 独立复算参考代价：`2.8370359249502677`；独立代价验证：PASS；绝对误差 0
- 查询后 Costmap：`NO_CHANGE`；恢复第一次和第二次均 `equal_h0=true`
- Execution Proof：`CONTROLLED_EXECUTION_VERIFIED`；正式资格：`SOURCE_BOUND`
- 清理：PASS；受控进程有界退出

## 验收矩阵

| 门禁 | 结果 |
|---|---|
| AV-T1 Graph 源码收尾与 C++ 回归 | PASS |
| AV-T2 独立 Graph 证据及篡改反例 | PASS |
| AV-T3 完整 PREPARE 与 Runner 控制 | PASS |
| AV-T4 失败证据路径 | PASS（离线反例覆盖） |
| AV-T5 Jazzy Debug 构建及部署身份 | PASS |
| AV-T6 同环境完整真实 PREPARE | PASS |
| AV-T7 Controlled Graph、H0、Permit | PASS |
| AV-T8 一次真实 Action 及终态 | PASS |
| AV-T9 有效路径及独立统一代价 | PASS |
| AV-T10 查询后恢复及 Execution Proof | PASS |
| AV-T11 清理、来源保护与 Git 覆盖 | PASS |

## 证据文件

小型原始证据位于 `TAG_CH2_C4_1_C2_VERIFY_1_GRAPH_FIX_1_ACTION_VERIFY_ARTIFACTS/`，包括 Passive/Controlled Graph、两次 Qualification、Request、Audit、H0、环境复核、Execution Proof、清理和运行结果。关键 SHA-256：

- `controlled_query_audit.json`：`a09d3caa072fa98f5db201896ad76ae74e1e2785d77b76d096f37c6613eb3523`
- `controlled_request.json`：`cded09a3d8dd1070543ada15331581379e6fc66963404c27868b9b69afeb194f`
- `pre_query_qualification.json`：`9615d7bab3662b0f2df662a1935539ceb0b7419c37fac94da13a4d2cf100abfc`
- `execution_proof.json`：`28f44ae115aadb4c07d84fa1db4dc0824c25b7adbc584a5844d56ed5bddaf809`
- `zero_action_graph_result.json`：`0fbbe10a6475f1bd6f2929b53c85baed7d6ebeeb7ee5674d8df54f18cb11da2c`

本次没有发送 `NavigateToPose`，没有执行其他关系、M² 批次、参考矩阵或 L3 授予。严格地图同源及后续 C4 阶段问题仍按台账保留。

## G. 历史被动 Graph 证据勘误

`TAG_CH2-C4-1-C2-VERIFY-1-GRAPH-FIX-1-ACTION-VERIFY` 的原始被动 Graph 证据以本报告所列的 27 次观察、1315 ms 为准。此前报告中的“22 次观察、1060 ms”属于同一阶段的 PREPARE-VERIFY 运行，误引用到 ACTION-VERIFY 摘要；本勘误只修正元数据引用，不修改原始证据文件、不重新执行真实 Action。离线 AV-T2/AV-T4 测试已覆盖被动 Graph 独立复核及篡改反例。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式运行入口、测试和验证代码均已纳入算法仓库；Docker/ROS/Nav2 为已记录的外部依赖。
