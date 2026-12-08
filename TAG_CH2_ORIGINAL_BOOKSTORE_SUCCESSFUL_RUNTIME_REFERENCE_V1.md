# Original MRTSP baseline — Bookstore successful runtime reference V1

状态：`REFERENCE_COMPLETE / HISTORICAL_RUNTIME_REPORT_SUPPORTED`

本文记录统一实验框架下的 Original MRTSP baseline；不声称是未经项目导航行为调整的上游程序。当前 Explorer 包含统一的抢占防抖和自动返航配置。

## 独立成功样本

| 样本 | Algorithm SHA | Explorer SHA | Run/证据 | 结果 |
|---|---|---|---|---|
| 2026-12-07 identity verify | `31ced2a2a3ad4f970608d8b53ef19e76ddea8d2a` | `b22ad1a905b647eac65c2733e8b9d71b92f84c39` | `/home/robot/TAG_CH2_E2_DEPLOYMENT_IDENTITY_FIX_20261207/bookstore_original_verify/` | `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED` |
| 2026-12-06 pilot R2 | `c55a8d5f01feedcaaf536eb55afa2e22dc12e1ab` | `87e32da84764c55a178aee89950564b0849d0463` | `E2-PILOT-P01-ORIGINAL-20261206-R2`；原始根目录见三模式报告 | `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED` |

两个样本保持独立，不拼接源码、Manifest、指标或 Goal 记录。第一样本的报告记录一次 Start、11 次 NavigateToPose、返航 UUID `3b7d196bc253c2d2b2e1c06a149f5506`、Stop 与进程清理确认；第二样本报告记录 12 次 NavigateToPose、返航 dispatch 12。以上属于 `REPORT_SUPPORTED`；本轮未重启真实 Bookstore。

## 环境与配置

- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`（历史报告确认）。
- Original 使用 `ORIGINAL_MRTSP`、`original_mrtsp`、`mrtsp_solver=dp`；`query_budget=NOT_APPLICABLE`，不启动 TAG_CH2 online 节点，也不提交额外 ComputePathToPose。
- 共同冻结条件：`autostart=false`、`use_sim_time=true`、`max_candidates=12`、`horizon=8`、preemption/escape/blocked-goal/return-to-start 开启、near-goal threshold `0.50 m`、persistent lifecycle gate。

当前仓库配置 SHA-256（`SOURCE_CONFIG_VERIFIED`，不冒充历史运行文件 SHA）：

| 文件 | SHA-256 |
|---|---|
| `scripts/e2/e2_pilot_configuration.json` | `4be1336f344e7429800923d44204ef2cd77532a30de2c2ce045a7b9d951f5a7f` |
| `scripts/e2/config/original_mrtsp_explorer.yaml` | `b2f8b5875d0adb560dfd294a3d5c27b0aceba870fb92f4f5348c56a0866ceaa8` |

历史成功样本未保存上述文件的逐文件历史 SHA，标记 `NOT_VERIFIED`。第一样本报告保存的原始证据 SHA 包括 `frontier_explorer.log=9d53f64a4e63aa97c780c2572e1a793c88fcf31c88f4e85d8ea5702695140693`、`decision_navigation_closure_summary.json=02cc5ba96288a9a09206f33d0b5677089f5cb76a2826d8f59ac826ec184d4fea`。

## 适用范围与限制

这是工程成功样本和复现参考，不是完成率、优越性或统计显著性证明。未来运行必须使用新 Run ID、当前实际双仓 SHA、实际 Manifest 和 Start 前正式参数门禁；历史成功不授予新的真实运行权限。
