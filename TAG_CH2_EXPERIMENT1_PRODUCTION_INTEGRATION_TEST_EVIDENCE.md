# Production Integration Test Evidence

任务：`TAG_CH2-EXPERIMENT1-C1-PRODUCTION-INTEGRATION-AND-REAL-CAPTURE-READINESS`

## 当前源码测试

| 命令 | 结果 | 类型 |
|---|---|---|
| `python3 scripts/experiment1/test_capture_chain.py` | 12/12 PASS | `SYNTHETIC_TEST` |
| `PYTHONPATH=scripts/experiment1 python3 -m unittest -v scripts/experiment1/test_c1_production_integration.py` | 4/4 PASS | `REAL_C1_RAW_OFFLINE` + `STATIC_REVIEW` |
| `PYTHONPATH=scripts/experiment1 python3 -m unittest -v scripts/experiment1/test_reference_context_compatibility.py` | 2/2 PASS | `REAL_ROS_EVIDENCE_REVALIDATION`（不启动 ROS） |
| `python3 scripts/c3/tests/test_c4_3_single_episode_capture.py` | PASS | `SYNTHETIC_TEST` |
| old C4 source identity/exporter/new pilot/readiness tests | PASS | `SYNTHETIC_TEST` |
| real gate shell invocation | exit 3，拒绝执行 | `NOT_VERIFIED` |

## Jazzy Debug 构建

镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，按 `TAG_CH2_BUILD_ENV.md` 只读挂载算法和 Explorer，在 `/tmp/tag_ch2_e1_c1_debug_ws` 构建，未启动 Gazebo。

- 3 packages compiled successfully。
- `tag_ch2_path_refinement` CTest：17/17 PASS。
- `tag_ch2_ros_adapter` CTest：23/28 PASS。
- 失败 1—3：`TagCh2FrontierBatch` typesupport undefined symbol。
- 失败 4—5：历史 `/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/...` 输入不存在。

因此本报告记录构建成功和已通过测试，但不把 adapter 全量回归记为 PASS。

## 证据完整性

关键测试证据为当前源码现场运行结果；历史 C1/C2/C3 原始内容留在仓库外，报告记录固定路径和身份。没有虚构运行日志、ROS Action 结果或 K8 真实 Manifest。
