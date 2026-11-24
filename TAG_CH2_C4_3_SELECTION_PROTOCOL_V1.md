# TAG_CH2 C4-3 先导实验选择协议 V1

协议身份：`aee7705019f76e21ce16aefc3c187412ef829f8dac6bae7a04c1b6fe5a798716`

本协议冻结先导采集计划，不代表任何 episode 已真实执行，也不产生 dataset_id 或 C4 数据集准入资格。机器语义载荷见 `TAG_CH2_C4_3_SELECTION_PROTOCOL_V1.json`；身份由 C1 canonical 编码对 `identity_payload` 重算，文件路径、时间和 Git 提交不进入身份。

## 采样单位与计划

采样单位是一次实际启动的探索 episode 中的一个固定 C1 问题。`environment_id` 标识环境，`episode_id` 标识一次探索启动，`capture_sequence` 从 0 开始表示该 episode 内实际采集顺序，`problem_id` 是严格 C1 内容身份，`case_id` 由 C4-3-A 的既有算法生成。有向关系和 A/B 风险口径不是独立案例；同一 episode 的多个问题也不拆成多个独立 episode。

计划为 9 个 episode 位置：M=2、3、4 各出现 3 次，顺序为 `2,3,4,2,3,4,2,3,4`。每个位置最多选择一个问题，最多选中 9 个，预期 5—9 个但不补采。配置为 `max_candidates=12`、规划视距配置 4，实际 `K=min(4,M)`；运行计划上限为 90 秒、最多导出 3 个问题、最多 3 个导航目标、每 episode 最多选择 1 个。

环境与启动入口沿用已核查的 bookstore/C4-1-C1 部署来源；本阶段不启动环境、不修改运行器。新运行必须在启动探索前形成 `selection_protocol_id`、`pilot_slot_id`、`environment_id` 和 `episode_id`。

## 选择规则

规则名：`FIRST_STRICT_C1_VALID_MATCHING_TARGET_M`。在实际采集序号升序中，严格 C1 验证通过、元数据身份通过且候选数等于目标 M 的首个问题标记 `SELECTED_PRE_QUERY`；后续同 episode 问题标记 `NOT_SELECTED_AFTER_FIRST_ELIGIBLE`。目标不匹配、C1 失败、元数据未解析分别保留对应失败状态。选择只使用查询前白名单：候选规模、规划视距、M²关系数、候选空间距离、frontier_size 信息增益和冻结 OccupancyGrid 栅格统计。

禁止使用参考代价、查询成功率、风险资格、策略结果或首目标翻转结果。选择事实与后续参考/风险资格分离；后续失败不能撤销已记录的选择事实。

## 元数据与历史边界

采集元数据格式为 `tag_ch2_c4_capture_metadata_v1`，必须逐项绑定 environment、episode、sequence 和 strict C1 problem ID，并可附带 `selection_protocol_id`、`pilot_slot_id`、Problem manifest SHA 和采集事件来源。内容缺失或旧 run-only 文件为 `CAPTURE_METADATA_UNRESOLVED`；明确矛盾拒绝，不生成 case_id。当前没有新 episode 和新选中案例。

历史 M=2 问题 `2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478` 及历史同一 episode 的三个 M=3 问题记录在 `TAG_CH2_C4_3_HISTORICAL_CAPTURE_INDEX_V1.json`，不纳入本轮 9 个新计划位置。历史 M=3 首问题仍为 `BLOCKED_GRAPH_SOURCE_IDENTITY`；未知字段保持未知，不推测补齐。

本阶段仅完成离线协议和选择函数；真实采集、ROS/Nav2、Action、参考查询、正式 dataset 均为 `NOT_VERIFIED` / `NOT_GRANTED`。
