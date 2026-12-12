# TAG_CH2 Experiment 1：Reference Chain 兼容性报告

结论：`EXPERIMENT1_REFERENCE_CHAIN_NOT_VERIFIED`。

## 已实现并验证的边界

`validate_reference_context_binding` 对 Problem 与离线 C2 Context 比较：Problem、Scene、Episode、Candidate Count、configured/effective horizon、Map、Costmap、Planner identity 和 relation count。全部一致时返回 PASS；Costmap identity 改变时实际抛出 `REFERENCE_CONTEXT_SOURCE_BINDING_INVALID`。函数明确返回 `compute_path_submissions=0` 和 `reference_results_consumed_by_selection=false`。

测试位置：`scripts/experiment1/test_capture_chain.py::test_reference_context_binding_and_mismatch`。

## 尚未完成的生产链证明

本轮没有调用完整的 C2/C3 batch runner，没有提交 ComputePathToPose，没有生成 Planner 结果，也没有验证真实 Planner 清理、路径有效性、超时和 reference 资格状态。因此不能声明：

- 新 K=8 Problem 已通过完整 C2/C3 生产批处理；
- 所有 M² 查询均实际提交并正确归档；
- 参考矩阵已达到论文样本资格；
- 任何 reference 结果为 `B3_CURRENT` 或其他严格在线资格。

这一区分是有意保留的：离线身份适配器通过，不扩大为完整真实参考链通过。
