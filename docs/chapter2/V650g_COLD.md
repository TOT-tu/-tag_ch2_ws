# V6.50g 启动前退出时序

650029（Corridor C0-N2 ME）在 planner_server/change_state 回包超时后 180 轮未通过。无 Start 和导航动作。主进程 53 的 start_ticks 为 4177681，受控 SIGTERM 后即时 R，等待期结束已 Z。清理器对绑定的同组子进程 270 发送 SIGKILL，主进程 -15，进程组清空，容器移除。~/TAG_CH2_V650/runs/650029 原有 14 份文件 SHA-256 一致，新增 COLD 回执保留原 HOLD，恢复队首 650129。

本阶段开始 WFD 运行期选点允许地图年龄小于 15 s、TF 绝对时差小于 2 s，启动前仍为 5 s 和 1 s。外部返航最多三次，取消与中止均可重试，三次未成功按终态与 UUID 核验失败。后续跨版本对比需披露这些运行条件变化。未改冻结算法与导航参数。

|命令|结果|
|---|---|
|scripts/eval49 下 PYTHONPATH=../e1 python3 -B -m unittest test_formal test_batch test_shutdown test_response|39 PASS，含 650004、650029 回放、身份错配、主进程未退出、错误强杀对象|
|bash scripts/eval49/check_entry.sh|15 PASS，含取消重试、三次失败、WFD 运行和准入阈值|
|bash scripts/eval49/sandbox.sh|3 PASS|
|python3 -B scripts/e2/test_episode_metric_boundary.py|12 PASS|

首轮误将主进程归入子进程 PIDFD 清单，修正为读取独立主进程身份后通过。冻结清单依赖均已跟踪。在线效果待后续回执确认。
