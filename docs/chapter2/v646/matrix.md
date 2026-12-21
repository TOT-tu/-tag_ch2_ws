# V6.46 离线验收矩阵
初始 NOT_RUN，实际结果见 V6.46.md。
- 归档清单 → 原件逐项哈希，O/J 身份、同种子、事件与目标终态一一对应。
- Explorer consider_preempt_active_goal → has_stable_replacement_candidate，原始日志与里程计重算 71 行，核对首条零值长尾 9 例、地图更新、替代漂移、终态原因及时间窗口。
- build_candidate_pool_snapshot → 40 次 J-DA 实际派发重建，纯距离入池和选点核对，最近保底、容量、增益补齐挤出与边缺失。
- 反例覆盖近点被挤、替代漂移、非零增益、无后继目标。生产变更、闭环收益 NOT_RUN。
