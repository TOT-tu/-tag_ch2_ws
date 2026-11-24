# TAG_CH2-C4-1-C2-VERIFY-1-GRAPH-FIX-1-PREPARE-VERIFY

状态：`INCOMPLETE`（真实零 Action Graph 验证已完成，但本轮入口未保存同一环境内的 H0-after 取样证据，不能宣称 PV-T7 完整通过）

## 身份与构建

- 算法源码冻结：`6cca5553a5d93648cdf18c8b685c3df200463214`
- Explorer：`37db975e0ec26cba504a194b0d5dad2a22d6d012`
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- ROS：Jazzy；构建类型：Debug；`NDEBUG`：未定义
- 构建目录：`/home/robot/TAG_CH2_C4_1_C2_GRAPH_FIX_1_PREPARE_BUILD_20261124/deployment_ws`
- Controlled Probe SHA-256：`3e3d8b1ebaccc4af01d5a2592bcfac66f2b9b25b855c086dfe550fdb10a50c4d`
- Passive Probe SHA-256：`6f9c7f1943dbaf4edc8320c27192086d0086d005f6cb43211eb19a6834983645`

PV-A 修改了两个 Probe 的 Graph 终止语义、未知 QoS 映射和完整 Graph 审计；并扩展了 F-T1..F-T6/GF-T1..GF-T6 断言。PV-A 离线测试通过，Jazzy 相关 5 项 CTest 通过。

## 真实零 Action 运行

运行入口：`scripts/c3/run_c4_1_c2_graph_fix_1_prepare_verify.sh`。该入口只调用 `PREPARE_ONLY`，没有 `--execute-one-action` 路径，也未启动 Explorer。

- 证据目录：`/home/robot/TAG_CH2_C4_1_C2_GRAPH_FIX_1_PREPARE_VERIFY_20261124`
- Problem：`5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126`
- Context：`ce09728b84d8e5f586ade289b269b29416ecf7d91d2eb8f1cc7c69ea112629ab`
- 预检 Qualification SHA-256：`2ffd07992a130d7ec80a34941988c46d3b08d2ee70ed8700cdad8d4596868468`
- 计划关系：`0 -> 2`，`relation_index=1`，`planned_sequence=1`，`query_id=2`
- Python 预检：PASS；H0 before：PASS；Planner ACTIVE：PASS
- Passive Probe：退出码 0，`status=PASS`，`graph_confirmation=GRAPH_CONFIRMED`，Action 提交数 0
- 观察数：22；确认耗时：1060 ms；metadata pending：1；末次状态：`GRAPH_VALID`
- Graph 结果：`CONFIRMED_AFTER_METADATA_PENDING`
- 有效观察的 Publisher 数为 1，六字段及完整 GID 与本次 Qualification 一致；三个服务数量均为 1，服务身份检查均通过；最后两次有效观察相隔 51 ms，但此前有效观察序列已在 959/1009/1060 ms 连续稳定，满足确认所需的 100 ms 间隔（首个有效观察在 959 ms）。
- 清理：PASS；两个受控进程均有界退出，`cleanup_audit.json` 状态为 PASS。

本次观察真实复现了：先出现 `GRAPH_SOURCE_METADATA_PENDING`，随后恢复为 `GRAPH_VALID` 并确认。该结果支持 `CONFIRMED_AFTER_METADATA_PENDING`，但不能单独证明历史故障的唯一因果根因。

## PV 门禁矩阵

| 门禁 | 结果 | 证据 |
|---|---|---|
| PV-T1 代码收尾 | PASS | Git 源码、离线 Graph 测试 |
| PV-T2 离线测试 | PASS | F-T1..F-T6、GF-T1..GF-T6 全部通过 |
| PV-T3 Jazzy Debug 构建 | PASS | 固定镜像构建日志，相关 CTest 5/5 |
| PV-T4 部署身份 | PASS | 构建 SHA、镜像 ID、两个 Probe SHA |
| PV-T5 Python 预检 | PASS | `run_result.json`、Qualification |
| PV-T6 真实 C++ Graph | PASS | `zero_action_graph_result.json` |
| PV-T7 H0-after 与零 Action | INCOMPLETE | 零 Action 有完整证据；本轮未在 Probe 退出后再次取 Costmap |
| PV-T8 清理及来源保护 | PASS | `cleanup_audit.json`、C1 输入未修改 |

## 证据与边界

可审查小型证据位于：`TAG_CH2_C4_1_C2_VERIFY_1_GRAPH_FIX_1_PREPARE_VERIFY_ARTIFACTS/`。

- `zero_action_graph_result.json`：SHA-256 `167e6a3635b845b82afbb82f212a2bf99ed49a1e6e8a9e4e76d227ee401b2ea0`
- `pre_query_qualification.json`：SHA-256 `2ffd07992a130d7ec80a34941988c46d3b08d2ee70ed8700cdad8d4596868468`
- `run_result.json`：SHA-256 `3b45c94431d7a8efa68bbd384fd7eebeabbbd36742e8cf31a0e9fd6fd5add23f`
- `cleanup_audit.json`：SHA-256 `721795a949a70bef095f7057d798b88d9f23515467cf7a9e26dfb466fbdca4ba`

历史 DIAG-2 原始证据未修改，原摘要仍为 controlled audit `b15a3df25d3c5175afceaff9a68f848d1d60cf2118c2fc09ebfc71b36d09ba0c`、qualification `22f435fef456de492751b8837bfebd4d6255943d685ba3600aaa7ec289d90980`、request `6c5c27b03999e0e75ec52799ddcd4fec2fb8472bf0f5a3180b0808fccb23e46d`。

本轮没有 ComputePathToPose、NavigateToPose、C3 Batch 或参考矩阵生成；`REAL_ACTION_VERIFIED=NO`、`REFERENCE_MATRIX_GENERATED=NO`、`L3_GRANTED=NO`。下一步仅需在获准的后续受控运行入口中补齐同一环境的 H0-after 取样，不应据此扩大为真实 Action 或 C3 查询。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式 Python/Shell 入口、两个 Probe 和相关测试均已纳入算法仓库；Docker/ROS/Nav2 属外部依赖，镜像身份和复现条件已记录。
