# TAG_CH2 C4-3-C2 Pilot Execution Plan V1

本文件是下一阶段真实执行计划，不构成当前 C4-3-C1 的运行授权。C4-3-C1 期间 `REAL_PILOT_EPISODE_COUNT=0`、真实 ROS 环境启动数为 0、Action 提交数为 0。

## 两段式流程

第一段按冻结协议顺序执行 `PILOT-01` 至 `PILOT-09`，每个 slot 使用独立 bookstore episode。每个 episode 最多 90 s、3 个导出 Problem、3 个 `NavigateToPose` 目标和 1 个入选 Problem。实际数量是上限而非保证；所有尝试、失败、未导出和未入选记录均保留。严格 C1、实际事件顺序、capture metadata、配置身份和目标 M 均通过后，选择实际采集顺序中的首个 `SELECTED_PRE_QUERY`，随后原子冻结 `capture_attempts.json`、`capture_records.csv` 和 `selection_result.json`。

第二段只对已冻结的入选案例执行 M² 参考查询和 A/B 风险证据获取。全部九个 slot 均有合格案例时的理论关系上界为 `3*(2²+3²+4²)=87`，不代表当前授权的 Action 数量。每个实际案例的 M² 关系从严格 C1 关系集合推导，不接受调用方填写的数量。可信 `NO_VALID_PATH`、参考资格失败或风险资格不足均保留原事实，不替换 Problem、不补采 episode、不以启发式代价补全。

## 身份与门禁

必须绑定 `selection_protocol_id=aee7705019f76e21ce16aefc3c187412ef829f8dac6bae7a04c1b6fe5a798716`、`capture_configuration_id`、slot、episode、capture sequence、Problem ID、Problem manifest SHA 和实际来源。参考入口在 ROS 初始化前检查冻结选择文件、配置摘要、镜像身份及 Git/probe 来源；缺少 `SELECTED_PRE_QUERY` 或身份不一致立即拒绝。查询使用现有 C3 coordinator/runner，不创建第二套 Action 生命周期。

## 安全边界

全部查询和风险导出完成后才进入 C4-3-D。真实运行保留立即 Stop、逐边 H0 恢复、Action 终态和容器实际删除证据。`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、严格地图同源、跨冻结在线能力和论文性能结论不因本计划自动改变。
