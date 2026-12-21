# V6.45 IN_PROGRESS 离线验收
下列目标在隔离 Jazzy 环境通过。首次历史回归与构建容器重叠导致独占检查失败。构建结束后重跑，主套件 36 项中 35 通过，隔离链路在专用容器另行通过，施种测试通过。独立部署及闭环待验。
- PASS_TARGET test_tag_ch2_v6_7_candidate_gain_prefilter
- PASS_TARGET test_tag_ch2_decision_cycle
- PASS_TARGET test_tag_ch2_full_plancost
- PASS_TARGET test_tag_ch2_v6_4_max_feasible_dp
- PASS_TARGET test_tag_ch2_v6_1_explorer_acceptance
- PASS_TARGET test_preemption_flow
- PASS_TARGET test_unified_navigation_dispatch
- PASS_TARGET test_control_service_and_idle
- PASS_TARGET test_tag_ch2_v6_7_prefilter_production
- PASS_TARGET test_tag_ch2_v6_1_r2_prepilot_rework
