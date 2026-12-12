# K=8 Production Parameter Chain Report

状态：`EXPERIMENT1_K8_PRODUCTION_CHAIN_OFFLINE_PASS`。

链路已固定为：Experiment1 config `configured_planning_horizon=8` → real runner delegated command → C1 runner 的 `--experiment1-mode` 分支（K 上限 8）→ existing launch `planning_horizon` → C++ exporter `positive("planning_horizon",3)` → frozen bundle 的 configured/effective horizon → C1 manifest。

旧 C4 默认路径保持 `configured_planning_horizon<=4`；只有显式 Experiment1 mode 使用上限 8。`capture_sampling_mode=DISTINCT_CANDIDATE_BATCH_FIRST_SUCCESS` 只改变批次采集行为，不改变 Ours 离线评价身份。

证据：4/4 production integration tests、Jazzy Debug 编译、`test_tag_ch2_batch_sampling` PASS。历史 M=2/5/6/7 是 K4，已被 gate 拒绝，因此没有伪造 K8 Manifest。

边界：本轮没有真实 ROS K8 Exporter/Manifest；adapter CTest 全量仍有 5 个既有环境/历史输入失败，见主报告。
