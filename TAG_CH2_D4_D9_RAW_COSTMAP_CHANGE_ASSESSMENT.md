# D4—D9 Raw Costmap/Currency 来源评估

## 证据结论

D4—D9 的 Currency diagnostics 逐次报告 `raw_cost_changed=true`；D4 同时报告 `occupancy_changed=true`，D5—D9 的 stale 记录只报告 raw cost change。D6 是 Initial Freeze，D4/D8/D9 是 Decision Currency Observation，D5/D7 是 query 后的 pre-submit Currency。D4—D9 的触发阶段不同，不能统一写成 post-query failure。

生产实现 `observe_full_currency()` 比较冻结与当前 map/cost/candidate 的版本与几何：raw cost 通过 `content_version` 比较，occupancy、epoch、geometry、candidate identity 等分别判断；任一变化都会使 Currency 非 CURRENT。该实现没有在本次任务中修改。

## 地图内容资格

归档只有两条 `/local_costmap/costmap` 快照，分别为 sim 32.5 和 37.05，几何均为 120×120、分辨率约 0.05，但原点不同；两条 payload 可比时逐元素差异为 5267 个栅格。它们只覆盖 Goal 1/Goal 2 早期窗口，不是 D4—D9 的 raw/global costmap 历史，因此不能外推到六次失效。

没有完整 `/map`、`/global_costmap/costmap_raw` 历史，也没有 D4—D9 对应快照。故不能计算 D4—D9 的空间变化率、变化区域、路径走廊交集或候选前沿邻域关系。`SPATIAL_CHANGE_NOT_VERIFIED`。

## H1/H2/H3

- H1 Planner 查询增加冻结暴露时间：有线索但未确认。D5 包含 Phase 1 和 Phase 2，两个查询均成功，随后在约 0.818 s freeze-relative offset 的 pre-submit 阶段失效；D7 Phase 1 成功后在约 0.448 s 失效。但没有可跨决策对齐的 request/steady 起止和地图更新事件，不能作因果结论。
- H2 Raw Costmap 本身频繁变化：部分确认。D4—D9 的诊断标志反复报告 raw cost changed；空间内容和更新来源未确认。
- H3 Currency 对全局版本变化敏感：设计层面可能，但未能证明变化与决策无关。生产实现按 raw cost 版本变化使整体 Currency stale；是否影响候选/路径必须有完整地图和冻结输入才能判断。

## 结论类别

`CURRENCY_INVALIDATION_CAUSE: PARTIALLY_IDENTIFIED`

上游可确认到“冻结后 raw cost 版本变化（D4 另有 occupancy 变化）”，但不能确认具体栅格、更新来源、是否位于决策相关区域，也不能确认 Planner 查询是主要原因。当前证据不支持修改 Currency 安全语义。
