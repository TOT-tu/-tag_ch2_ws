# V6.44 验收矩阵

初始均 NOT_RUN。输入取 V6.41 J、V6.42 O 真实冻结原件。只运行离线分析。

|项|生产实现及预期断言|
|---|---|
|身份|v643/analyze.py 重建十局 SHA、种子、配置、轨迹、45 次 J 派发与目标|
|候选|candidate_contract 及 mrtsp_ordering，357 条有效候选，零指数复原四名，核对 414 簇入池与方位代理|
|矩阵|full_plancost 及 da_etpp，逐有向边复算固定首点代价和历史 J 首点，拒绝缺边，消融记录失败反例|
|抢占|core_dispatch 日志，按派发匹配 43 条、时间范围、终态、首次剩余里程去重|
|边界|无新池边、真实可见收益、重跑里程时不外推。无 ROS、构建、部署|

最终运行 python3 -B docs/chapter2/v644/review.py。身份、原池、固定首点复算、历史改选、消融与 43 条事件核对均 PASS，详见 result.txt 和各 CSV。MRTSP 精确重放及新池缺边评估为 PARTIAL，仅给代理与可识别子集。新闭环、抢占行为变更和外部基线 NOT_RUN。Warehouse 修复 NOT_IMPLEMENTED，本轮只登记。
