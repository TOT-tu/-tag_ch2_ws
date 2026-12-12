# Real C1 Adapter Report

状态：`EXPERIMENT1_REAL_C1_ADAPTER_PASS`。

`scripts/experiment1/experiment1_c1_adapter.py` 先调用 `read_c1_problem`，其内部使用 `scripts/verification/validate_c1_problem.py::load_problem`，然后再验证唯一 capture event、runtime configuration 和 source identity。适配结果的 `c1_validation_origin` 固定为 `STRICT_C1_LOADER`，不会信任外部的 PASS 字段。

已实际加载 M=2、5、6、7 四个仓库外历史目录；每个目录均有完整 candidate pool、directed relations、map/costmap、manifest 和 validation report。篡改 `raw_costmap.bin` 触发 `STRICT_C1_LOADER_REJECTED`，删除 `candidate_pool.json` 触发 `HISTORICAL_C1_RAW_EVIDENCE_UNAVAILABLE`。

适配保留整数 Candidate ID、原始 sorted position、frontier size、代表坐标、frame、完整 relations 和 capture event 行号/哈希。历史配置是 K=4，因此四个结果的 `k8_configuration_match=false`，选择器以 `CONFIGURATION_MISMATCH` 拒绝，不能冒充 K=8 合格样本。

边界：历史 `source_map_association` 和 runtime scene association 仍为 `NOT_VERIFIED`；本报告不把历史 C1 证据升级为当前真实 K=8 ROS 证据。
