# Currency 下一阶段机制决策

决策：`CURRENCY_SPATIAL_EVIDENCE_INSUFFICIENT`

同时保留：

`CURRENCY_INVALIDATION_ROOT_CAUSE_NOT_VERIFIED`

## 已支持结论

- 停止机制与事件传播问题已经可以通过结构化事件修复，不需要改变 Currency。
- D4—D9 的诊断均显示 raw cost 版本变化；D4 另显示 occupancy 变化。
- 变化发生阶段分别是 Initial Freeze、Decision Currency Observation 和 pre-submit Currency。
- 只有两条早期 local costmap payload；它们不能代表 D4—D9，也不是 Algorithm 的完整 raw/global costmap 历史。
- Planner 查询耗时与失效时序有线索，但无法跨时钟严谨建立因果关系。

## 不授予的资格

`CURRENCY_REDESIGN_AUTHORIZATION: NOT_GRANTED`

没有证据支持把变化限制为决策无关区域，也没有证据支持放宽全图 Currency。不得增加恢复预算、延长 8 秒墙钟、关闭 Currency 或改成路径局部判断。

## 最小观测增强设计（只设计）

每次 Freeze、Currency invalidation 和恢复结果最多保存有界记录：run/session/decision/batch/freeze identity；steady timestamp；map/cost topic；几何元数据；receive/content version；哈希；触发阶段；变化标志；候选 batch/source generation；Planner query id 与相对耗时。地图 payload 仅在首次 invalidation、连续恢复末次和最终停止各保留最多 1 条/主题，单条上限 256 KiB，超过则记录 `truncated=true` 与 SHA-256；总预算 2 MiB/episode，超限只保留摘要。

采样不阻塞决策线程、不改变资格判定；原始 payload 仍需与运行身份绑定，不能用当前地图替代历史冻结输入。下一步应先做离线/受控合成回放，再由 GPT 单独授权是否开展新的受控 Bookstore 观测。
