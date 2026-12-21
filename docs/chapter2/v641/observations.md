# V6.41 首两次启动核查

独立摸底命令从 ~/TAG_CH2_V641 执行，PYTHONPATH 指向该目录的 source。pilot.py 的 run 会启动真实流程，仅在获得授权并确认新编号后使用。核查已有成功局可用 python3 -B ../tag_ch2_ws/docs/chapter2/v641/pilot.py audit 641001。compare.py 从 Algorithm 仓根用 PYTHONPATH=. python3 -B docs/chapter2/v641/compare.py 运行。

## B1-R1

641001 使用 20263403，88 项全部匹配，12 个 Action 终态，首次返航成功。独立检查保留 SLAM -6 和 image_bridge、SLAM 关机告警。18 份文件中最后一份早于桥接器信号 399.05 ms，桥接器退出 141.39 ms，Oracle 空闲，进程与容器清空。

11 次探索派发中 10 次使用切向。决策 6 排除首点 3，其原组合分已低于胜者，不能将里程缩短归于该保护。决策 13 带内只有一个首点，预测方向余弦约 -0.0985，执行 1 m 两弦夹角 151.38°。起步方向无法保证消除实际折返。

从请求到接受的中位时间 901.21 ms，矩阵段 779.12 ms，输入同步 18.66 ms，准备 52.38 ms，调用 Action 至接受 2.50 ms。各项中位数不可相加。重建 2 轮，提前唤醒与计时器各一次。两次取消后到下一请求累计 0.451 s，旧 J 三次累计 1.139 s。探索目标间终态到下次接受中位数从 0.912 s 到 0.921 s，未见整体交接提速。

## C2-R1 启动记录

641002 施种命令包含 20263406。controller_server/change_state 响应发送超时，Persistent GetState 初始 180 轮中 7 轮不完整、173 轮非全激活。诊断底层根因为 UNKNOWN。时间线仅 SESSION_STARTED，NOT_SENT，无 Explorer 或 Action，Oracle 不适用。清理升级 SIGKILL，控制组 EMPTY，benchmark DRAINED 仅余两个 Z，容器删除确认。保留启动失败，不计探索成败，编号不再使用。
