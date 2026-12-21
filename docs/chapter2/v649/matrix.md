# V6.49 验收矩阵
初始 NOT_RUN。依次验收固定上游提交与差异、Jazzy 构建、WFD 边界/选点、ME 待命和终态、调度原子认领与重启、四方统一 Start/返航/终态/清理、8 个 G0–G8 试跑、证据回读。未通过不授权后续阶段。

|生产入口|输入与断言|状态|
|---|---|---|
|build.sh|固定镜像/两仓差异检查，三包串行编译|PASS|
|external.wfd|上游 24×16 双簇选远端，空池、全未知、右边界、上边界|PASS|
|me_command / me_status|真实节点模拟 Action，待命超过定时周期无目标，Start 后一目标，真空池及取消确认。协议反例含 UUID 错配、黑名单|PASS|
|batch / completed|96/48/4 选择、8 工程清单，改种子、正式身份、未完成认领及重复 Start 拒绝|PASS 单元，跨批续跑 NOT_RUN|
|episode.main|模拟激活超时，确认未进采集与 Start，真实 sleep 进程组回收；Launch API 构图与活动状态拒绝|PASS|
|audit|645001 历史终态及轨迹，外来身份、未终态拒绝|PASS|
|pilot|两场景四方法各一次，清理和全部指标及现场回读|NOT_RUN|

## 首局后状态，以此为准

|项目|断言和实际结果|状态|
|---|---|---|
|649001 O12|种子、位姿、两次 readiness、44 项参数、唯一 Start、10 个 UUID、首次返航、Stop idle、地图与轨迹|PASS 分项|
|649001 退出|四组清空且容器删除，但 benchmark 返回 1，未形成 accepted.json|FAIL，HOLD|
|断点保护|已有未完成编号时，跨场景筛选仍拒绝|PASS 单元|
|响应检查|首局单次只读超时有后续 ACTIVE，双超时、change_state、无后续 ACTIVE 拒绝|PASS 离线，接入后 NOT_RUN 真实|
|指标序列化|旧局与 649001 的角度计数可写 JSON|PASS 离线|
|649002–649008、跨批成功续跑、冷启动换号、ME/WFD 真实终态与返航|硬故障即停，未实测，换号绑定未实现|NOT_RUN / NOT_IMPLEMENTED|
|正式配置|不得从单局外推，96 局只读|未冻结|
|公开证据|脱敏目录独立检出，全量 68 项哈希与本地逐字节比较|PASS|

## 续作前验收计划

- NOT_RUN。benchmark.launch.py 关闭 Gazebo 二次 Shutdown，保留异常退出监测，649009 无 Start，四组回收、主进程 0、无导航、删除容器。
- NOT_RUN。audit 在真实时间线核对异常 PID 信号后存活、写盘先后、终态与清理。反例覆盖运行期死亡、缺文件、未清空、异常 Launch、未知退出。
- NOT_RUN。649001 仅按原件核对跳过，不签发成功回执。649002 至 649008 依序执行，异常即停。
