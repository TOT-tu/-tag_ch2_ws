# V6.45 测试矩阵
初始均为 NOT_RUN，执行记录见阶段报告。
- CandidatePoolBuildRequest → build_candidate_pool_snapshot，最近点、同大小、超限、开关关闭及规范 ID。
- run_full_plancost → evaluate_distance_orientation，方向未改善、改善、反向保护、无航向、开关回归。
- OnlineDecisionNode → joint_snapshot → pool → traces，生产参数、矛盾配置拒绝、联合方案真实输入。
- Explorer consider_preempt_active_goal，首轮旁路、二次取消、终态后重选。
- 独立构建与运行门禁，双仓 SHA、十编号同种子、90 项参数、地图与导航终态、Oracle、清理、完整矩阵及预算。
- 同区组配对、折返、次大簇、旁路尾段及远程回读。HOLD 不补跑。
