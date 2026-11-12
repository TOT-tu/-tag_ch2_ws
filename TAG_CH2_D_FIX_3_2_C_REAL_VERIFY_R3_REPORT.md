# TAG_CH2-D-Fix-3.2-C-REAL-VERIFY-R3 报告

## 结论

真实冻结预检查通过；三次受控真实窗口均未达到 LEVEL-1/2/3。未修改算法或探索器，未由验证节点提交 `ComputePathToPose`。

## 身份与环境

- 算法 SHA：`b208167ec96f169f52246017fff57a507eeaab61`；探索器 SHA：`43c2d60b926190d615670d38f7d765124f42b037`。
- 使用 Jazzy benchmark 容器的既定 X11、`/dev/dri`、NVIDIA runtime 配置。bookstore、SLAM、Nav2 和 `GridBased` 正常运行。
- `/tmp/r3ws` Debug overlay 构建了探索器、核心与 adapter；安装后的 launch 文件包含 `ParameterValue`。实际 probe 二进制 SHA-256 记录在外部 `precheck/identity.txt`。
- 环境中只有一个正式探索器实例。它由既有 control 服务启动并按原有策略执行自身 `NavigateToPose`；验证节点没有发送 `NavigateToPose` 或接管导航。

## 预检查（run_id 3301）

`enable_real_query=false` 的真实 launch 成功。审计 JSON 显示：occupancy=8、raw_cost=4、candidate=1，所有拒绝计数为零；合法冻结身份为 joint snapshot 1、candidate pool 1、batch 1，`candidate_count=3`、`effective_horizon=3`。结果为 `REAL_QUERY_DISABLED`，验证节点 Action 提交为零。此项证明真实正式候选、双地图联合快照、来源 revision 和初始冻结路径可用。

## 真实查询窗口

| 运行 | run_id | 结果 | 查询/Admission/DP |
| --- | --- | --- | --- |
| run_01 | 3302 | 接收 5 occupancy、3 raw cost、1 candidate；成功冻结 7 candidates、`K_eff=3` 后发生 `HARD_INVALIDATION` | `submitted_q=0`，无 Action、Admission、矩阵更新或最终 DP |
| run_02 | 3303 | 准备期内收到地图，但无新鲜正式 candidate | 无合法冻结；零 Action |
| run_03 | 3304 | 准备期内收到地图，但无新鲜正式 candidate | 无合法冻结；零 Action |

run_01 的 `runtime_source=REAL_RCLCPP_NAV2_TRANSPORT`，但 Action 尚未尝试；其决策为 `NO_VALID_DECISION`、停止原因 `HARD_INVALIDATION`。run_02/03 因正常探索过程中没有新鲜批次，均以 `preparation timeout before a legal joint freeze` 有界退出。未重放历史候选或放宽任何 currency/Admission 规则。

## 停止、等级与后续

探索器最终用立即 stop 接口停止（`accepted=true, scheduled=false`）。最高真实等级为 `NOT_VERIFIED`；严格地图同源仍为 `NOT_VERIFIED`。没有 Level-1 Action 终态，故不存在 Level-2 Admission 或 Level-3 DP 证据，也不具备进入 D-Fix-3.3 的真实闭环验收条件。

外部原始证据：`/home/robot/TAG_CH2_D_FIX_3_2_C_REAL_VERIFY_R3_20261112`（`precheck/`、`run_01/`、`run_02/`、`run_03/`、`runtime/`），未纳入 Git。
