# TAG_CH2-E2-OURS-BOOKSTORE-FIRST-POST-RECOVERY-PILOT

状态：`INCOMPLETE（Start 前生产门禁失败，未正式交付）`

执行日期：2026-12-08（Asia/Shanghai）
Run：`TAG_CH2-E2-OURS-BOOKSTORE-POST-RECOVERY-20261208`
Algorithm：`4410617a17cc5000278f8c666653bfee5423fe79`
Explorer：`afb52e1cac7e3374589ba6c2ae09d2201c6feade`
模式：`TWO_STAGE_OURS_ONLINE`；M=12，K=8，Bq=3，Bdp=32，alpha=0.4。

## 结论

本轮完成了 G0/G1、Debug 构建、Manifest 验证、完整 E2→E1 preflight，以及真实 Bookstore Readiness-only。Persistent GetState、地图、TF、Costmap、ComputePathToPose、NavigateToPose 和 10 秒稳定复查均通过；但 Start 前参数门禁失败，因此没有发送 Explorer Start，也没有真实 Ours 探索 episode。

```
FRONTIER_EXHAUSTED              NOT_REACHED
RETURN_SUCCEEDED                NOT_REACHED
STOP                            NOT_APPLICABLE_TO_EPISODE
CLEANUP                         PASS（Readiness-only 受控清理）
OURS_METHOD_PARTICIPATION       NOT_REACHED
METHOD_SUPERIORITY              NOT_EVALUATED
```

不能将本轮标记为 COMPLETE，也不能把 readiness-only 当作探索结果。

## 身份与门禁

| 项目 | 结果 | 证据 |
|---|---|---|
| 双仓 HEAD/工作树 | PASS；源码工作树无 tracked production diff | 仓库检查、Readiness evidence |
| 镜像/Jazzy | PASS；镜像 SHA256 `8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` | `preflight_03/runtime_environment_fingerprint.json` |
| Debug/版本嵌入 | PASS；Algorithm/Explorer SHA 均可在二进制/库中核对 | 外部 build manifest |
| Manifest | PASS；隔离容器返回 `MANIFEST_VALID` | `/home/robot/TAG_CH2_E2_OURS_BOOKSTORE_POST_RECOVERY_BUILD_20261208/deployment_manifest.json` |
| RMW/domain | PASS；`rmw_fastrtps_cpp`，domain 231 | `preflight_03/runtime_environment_fingerprint.json` |
| E2→E1 preflight | PASS；E1 invoked，runtime_started=false | `preflight_03/episode/preflight_forwarding_status.json` |
| Persistent readiness | PASS；最终三节点 state id=3，10 秒后稳定通过 | `readiness_01/episode/persistent_lifecycle_gate_validation.json`、`environment_readiness*.json` |
| Start 前参数门禁 | FAIL | `readiness_01/episode/prestart_parameter_readback.json`、`prestart_parameter_gate.log` |

## 首个异常与停止原因

首个与准入直接相关的异常是参数回读：`PARAMETER_RESPONSE_INCOMPLETE:requested=32:returned=0`。该失败使 `prestart_parameter_readback.json` 为 `status=FAIL`，生产 Runner 正确禁止 Explorer Start。随后 Runner 的两个校验调用还因当前冻结脚本向 `prestart_parameter_gate.py` 省略其 argparse 声明的必需参数而输出 usage；这是后续证据链缺陷，不应掩盖首个回读失败。

直接停止原因：`PRESTART_PARAMETER_GATE_FAILED`。后续无法恢复的原因是本任务冻结版本不允许在不改变 Algorithm SHA 的情况下替换或绕过生产 Runner；继续发送 Start 会违反启动参数合同。没有尝试第二次 Start。

这不是 Currency 失败：尚未进入 Explorer Start、Decision、Planner query、NavigateToPose 或 Currency recovery。

## 实际运行计数

| 计数 | 实际值 |
|---|---:|
| Start 前环境尝试 | 1 次 readiness-only（另有 1 次 shell 参数错误 preflight，未启动环境） |
| Explorer Start | 0 |
| ComputePathToPose | 0 |
| NavigateToPose | 0 |
| Ours decision/query | 0 |
| Phase 1 / Phase 2 | NOT_REACHED |
| Risk×Sensitivity | NOT_REACHED |
| C_work 更新 / Final DP matrix | NOT_REACHED |

Readiness-only 的 collector 观测到 `distance_m≈9.86e-17`，但没有有效 episode，不作为运动或性能结果。

## 构建与测试

- 版本覆盖后的 Jazzy Debug 构建：3 packages finished，成功安装。
- path refinement CTest：16/16 PASS。
- ROS adapter CTest：24/26 PASS；2 个既有 C4-3 固定问题测试 FAIL，根因是引用仓库外不存在的旧 fixture：`/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/.../problem_manifest.json`。未把它们改报 PASS。
- 生产 preflight forwarding：PASS。
- Readiness-only 生产入口：Persistent gate、readiness、cleanup 均有证据；Start/action 计数保持 0。

## 交付与后续边界

大型原始日志保留在仓库外证据目录，仅提交本报告、结果 JSON、五类专项表和统一时间线。当前任务到此停止；不自动修复冻结 Runner、不自动启动下一轮 Bookstore、不进入正式论文实验。

外部证据根：`/home/robot/TAG_CH2_E2_OURS_BOOKSTORE_POST_RECOVERY_EVIDENCE/`。
本仓库当前仍保留用户已有的未跟踪文件，未纳入本任务提交。
