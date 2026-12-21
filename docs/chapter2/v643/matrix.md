V6.43 离线验收矩阵
- PASS analyze.py 读取十局原件，核验身份、种子、参数、导航闭合和里程残差。
- PASS 逐步比对 Explorer 端点日志、冻结候选、决策序号、实际派发目标，缺失的 O Top-4 不推定。
- PASS 对齐抢占时间、矩阵窗口和 odom 位移，检查与导航交叠。
- PASS 关键区组累计里程与路线分段核对，五区组汇总。
- PASS 核查 demo 面板与各包实际入口，区分可见和已验收。
执行 python3 -B docs/chapter2/v643/routes.py，result.txt 记录 2419 项核验、89 步和 56 个窗口。summary.csv 残差绝对值均低于 0.005 m。overlap.csv 只估计端点，O 最终集合与首次覆盖时刻 NOT_VERIFIED。demo 仅 STATIC_REVIEW。
