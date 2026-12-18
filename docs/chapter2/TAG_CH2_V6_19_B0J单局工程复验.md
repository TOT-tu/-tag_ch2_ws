# V6.19 双仓重新冻结部署与 B0-J 单局工程复验 · 2026-12-19

## REPORT_SUMMARY

工程局 87007 完成探索、返航和清理。只计一次工程 Start，正式 0/60。局内未见 87003 的连续全局未知拒绝。第 4 个目标长时间停滞，需独立诊断。当前范围止于本地归档，未推送或远程回读，未做正式科研交付。

Algorithm 开发仓起点 32d8076537c5c8ce562e9632b71a4ba2cdf31dc4。隔离副本以运行源码 faffbaa5db27ce0035d308747e69289af916d060 为基线，只修改包装器两处 Explorer 路径，冻结在 local/v619 的 2dfe83ebb635e5bb10abca6fb8dba5fb8c0d087f。Explorer 为 b1cf28ab1f767808ca9bb2b2b4bae4a1f90be27a。未改算法、Nav2、SLAM 或场景。两开发仓分支均为 feature/ch2-v6-clean-rolling-exploration。

## REAL_ROS 与 STRUCTURED_TEST_RESULT

|环节|结果|原始依据与解释|
|---|---|---|
|G0–G2|PASS|build.log、environment.log、deployment.sha256、进程映射与参数。复用 V6.17 Jazzy 镜像、runc/bridge、1 GiB shm、X11、llvmpipe、域 223。CONFIGURED_RMW 未显式指定，ACTUAL_RMW 为 rmw_fastrtps_cpp|
|87004|FAIL|种子 61700 产生已用计划键，身份登记拒绝，未创建容器|
|87006|PASS|种子 61900，无 Start。两次就绪间隔 13.765 秒，清理确认|
|87005|FAIL|种子 61901。Persistent 初始 180 秒超时。只读 GetState 得到 SLAM inactive，6 秒 43 帧激光，无地图发布者。未发 Start。E1 第 876–878 行退出，未到观察器、Explorer、算法和记录器启动处，保留清理摘要的未确认标记。实际启动的 Benchmark、控制会话已终止，容器已删除。未手动激活。相同配置在 87006 已正常激活，据此仅恢复一次|
|87007 G3–G6|PASS|种子 61902，模拟器施种未独立核实。B0/S0 初始位置误差 3.38 mm。两轮间隔 13.006 秒。读回先于授权和唯一 Start。FULL_PLANCOST_DA_DIRECTION_V1，自动启动、旧路径与基线回退关闭|
|G7|PASS|14 次决策，5 次结构或几何变化要求重建，9 次发布后派发。规划提交 155/450，139 成功、16 中止，全部终态确认。单批不超过 16，决策上限 150，未触发预算边界|
|G8|PASS|10 个导航 UUID 与终态匹配。Oracle 空闲，Stop 后 idle，观察器刷盘，记录器及进程关闭，容器删除，两个关键索引无差异，episode_final_admission 为 PASS|
|图形异常|FAIL|三次 Benchmark 均记录 RViz -11，根因未明。未切换渲染模式|

共 1 个构建容器、1 个环境预检容器、3 次 Benchmark，1 次工程探索，0 次额外参考查询，无 Start 后重跑。所有指标仅用于工程诊断。

## 候选、停滞和终止

9 次选点与 9 次派发前复核全部通过，全局未知拒绝 0。按决策、批次、源索引核对，9 个派发坐标与对应候选完全一致。第 2–9 次派发与最近一条 FULL_ENDPOINTS 日志中的同簇替代点坐标相符，匹配容差 0.1 mm。换点摘要无直接批次键，不能将坐标匹配升级为逐批原图严格同源。第 2 次从约 (4.14010, 4.72754) 调整到 (4.14010, 4.77754)，全局值从 -1 变为 0。

9 个前沿导航均以取消终止。1、2、3、5、7、8、9 在 0.21–0.49 m 内由 Explorer 按 0.50 m 规则提前完成。第 4 个目标反馈持续约 273 秒，13 次恢复，最终局部图时间戳 329.56 s 比检查时刻 329.55 s 超前 10 ms，触发 LOCAL_GRID_STALE_OR_FUTURE。第 6 个目标局部代价为 65。前沿耗尽后第 10 次导航返航成功。

第 4 个目标在仿真时钟 [76,136) s 的 500 条里程计位置均相同。625 条上游速度的线速和角速绝对峰值分别为 0.00191 m/s、0.04959 rad/s，均低于进程参数文件中的 0.03 和 0.08。平滑器输出 753 条均为零，碰撞监控输出无样本，不能按零速填充。参数服务未取得独立读回，死区解释与观测吻合，尚未证明上游微小命令的成因。建议下一步离线对齐路径、局部代价图、控制器命令和恢复事件。保留时效门禁及实验配置。

## 指标及复核方式

探索 337.28 s、35.651 m，返航 16.36 s、9.902 m，合计 353.64 s、45.553 m。时间来自仿真事件，距离来自里程计。生产固定 ROI 共 77,130 格，探索结束快照已知 70,279 格，占 91.1176%，返航后 91.1993%。这是已知区域比例，不能代表绝对真值覆盖。coverage.csv 沿用 V6.11 的 39,522 格诊断掩膜，末值 100% 不用于生产指标。种子不同，单局不能证明性能提升。

本机证据目录 /home/robot/TAG_CH2_V619。调用顺序为 bash build、bash pre、bash check、bash run 87005、bash pilot07。原 87004 拒绝记录见 run.first 与 recovery。包装器经 capture_e2_runner、E2、E1 进入 Persistent。构建为三包 Debug，关闭测试，宿主及容器均设 CMAKE_BUILD_PARALLEL_LEVEL=2、MAKEFLAGS=-j2，colcon --executor sequential，并发上限 2，直接 CMake 使用 --parallel 2，不并发多套构建。未重复 V6.18B 离线回归。

只读复核使用 sha256sum -c key.sha256 与 sha256sum -c runs.sha256。分析命令为 python3 gate.py.07 87007、python3 audit.py.07、python3 term.py.07、python3 bind.py、python3 window.py、python3 final.py。原始记录位于 runs/B0J_87007/episode，重点查看 frontier_explorer.log、decision_*、nav_diagnostic、metrics 和 process_cleanup_summary.txt。轻量摘录见 [本局证据](V619-results.txt)，[校验清单](V619.sha256) 以本机证据目录为根。原始日志不随 Git 分发。

RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS

ACCEPTANCE_EVIDENCE_INTEGRITY: PASS（本地原件，远程回读 NOT_RUN）
