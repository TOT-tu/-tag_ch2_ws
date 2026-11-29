# TAG_CH2-E2-OURS-FULL-EXPLORATION

## 状态

`PARTIAL_PENDING_GPT_REVIEW`

本阶段没有达到 `FULL_EXPLORATION_COMPLETED`。真实 Ours 算法确实启动并完成了两次精化导航闭环，但在第三次导航机会因生产安全门禁停止。

## 环境与身份

- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- Explorer 源码：`bea64925062a414fb58461bd1e10e1970b45202f`。
- 最终算法源码：`4b05e4970586ee79d411efc8eb914561e79f2cc3`。
- 成功正式运行 attempt_02 使用当时冻结的算法部署 SHA `d73f9cb925284290ed1d84a36588cfc5c5337fc2`；后续只修复运行器/采集器并重新构建，不能把后续 HEAD 倒写为 attempt_02 的运行身份。
- 外部证据包中的 `deployment_manifest.json` 是最后一次重建后的 manifest，SHA-256 为 `4223dd9b6bfaa401fe1393617babde34b1aecd47822a9187fd2b99f4daf2bf5e`，对应最终修复源码身份；attempt_02 实际使用的 d73f9cb 部署身份由 `tag_ch2_online.log`、进程身份和运行摘要记录，未将后续 manifest 倒写为 attempt_02 原件。

## 实际运行

T1 readiness 在 attempt_02 通过：clock、SLAM、`map→odom→base` TF、Costmap、Planner/Controller/BT Navigator 和两类 Nav2 Action 服务均就绪。唯一正式 Explorer Start 在 attempt_02 确认送达。实际生效配置为 `tag_ch2_refinement`、`max_candidates=12`、`planning_horizon=4`、`query_budget=3`、`dp_budget=32`、`phase1_alpha=0.4`，未运行 Original 或 Heuristic 对照。

attempt_02 的生产摘要：

| 指标 | 实际值 |
|---|---:|
| 决策请求 | 4 |
| ComputePathToPose 提交 | 6 |
| Admission 成功 | 4 |
| 工作矩阵更新 | 2 |
| NavigateToPose 提交 | 2 |
| 精化导航成功 | 2 |
| 连续严格成功最长序列 | 2 |
| Start→安全停止仿真时间 | 约 49.46 s（由 Explorer 日志时间戳派生） |
| 机器人距离 | `NOT_MEASURED`（采集器在 attempt_02 启动参数错误） |
| REDECISION_EXHAUSTED | true |

前两次决策均完成查询、Admission、矩阵更新和 NavigateToPose 成功。第三次机会先出现 `PREPARATION_TIMEOUT:INITIAL_FREEZE_ACQUIRE`，随后 `HARD_INVALIDATION:DECISION_CURRENCY_CHECK`，生产逻辑按边界耗尽重决策并触发 `REDECISION_EXHAUSTED`。这不是完整探索完成事件，也不能改写为正常覆盖完成。

## 恢复尝试与实际缺陷

attempt_02 的指标采集器因生产脚本读取不存在的 `a.period` 而退出；脚本声明的是 `--period-s`。已最小修复为 `a.period_s`，并提交到 `d73f9cb925284290ed1d84a36588cfc5c5337fc2`，随后又修复 runner 的 benchmark 进程组 readiness 检查与生命周期短暂失败处理，最终源码为 `4b05e4970586ee79d411efc8eb914561e79f2cc3`。

修复后的恢复过程中：

- 一次尝试因复制工作区身份未同步而在正式环境前阻断；
- 一次尝试发现上一轮 benchmark 子进程残留，造成仿真时钟跳变和 Nav2/TF 冲突，未发送 Explorer Start；
- 清理残留后再次启动，Nav2 lifecycle/readiness 未稳定达到可用状态，仍未发送第二次 Explorer Start。

这些尝试的原始日志和清理记录均保留，不能当作成功探索样本。

## 证据与清理

attempt_02 的 `cleanup_stop.log` 显示应用 Stop 已确认、Explorer 回到 IDLE；`process_cleanup_summary.txt` 显示 Oracle、Explorer、TAG_CH2、benchmark 及控制进程均完成有界终止。采集器错误日志也原样保留。恢复尝试均未确认发送 Start，按安全门禁停止并记录 `NOT_SENT`。

完整原始证据目录：`/home/robot/TAG_CH2_E2_OURS_FULL_EXPLORATION_20261129`；其中 `README.md`、`evidence_manifest.json` 和 `SHA256SUMS.txt` 区分原始文件与派生清单。`COVERAGE_REFERENCE=NOT_VERIFIED`，未计算虚假覆盖率。

## 验收结论

- T1 环境恢复：`PASS`（attempt_02）。
- T2 Ours 部署和参数身份：`PASS`（attempt_02，部署 SHA 单独记录）。
- T3 自主探索：`PARTIAL`（真实精化导航和地图/导航闭环有证据）。
- T4 完整探索：`FAIL/NOT_COMPLETED`（`REDECISION_EXHAUSTED`，无可信完成事件）。
- T5 证据与清理：`PARTIAL`（attempt_02 原始决策/清理完整；采集器在该运行中失败，修复后尚无新的正式 Start）。

`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。本报告不宣称完整探索成功，不自动进入其他算法对照或后续阶段。

## Git 与外部证据

本阶段需要提交本报告、结果 JSON、`TAG_CH2_OPEN_ISSUES.md` 及本阶段最小运行修复。大型日志、地图、构建和容器层不进入算法仓库。完整原始证据已上传至私有仓库：`https://github.com/TOT-tu/TAG_CH2_E2_OURS_FULL_EXPLORATION_20261129`，提交 `dc8b59f64bbb276ceb3671b2a64b32f16a3663ff`。
