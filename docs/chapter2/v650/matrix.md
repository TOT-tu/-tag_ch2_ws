# V6.50 冻结前验收矩阵
初始均 NOT_RUN。正式运行不在本次授权内。

|生产路径|测试输入和预期|
|---|---|
|contracts.plan / validate_request|96 唯一槽位，24 组四方法平衡，篡改、错号拒绝|
|batch / transport|空目录、半写、回执修改、重复、按场景区组恢复、批间锁和预检|
|episode / outcome|冷启动失败零 Start 零动作清理后一次换号，再失败停；有动作、清理失败、丢数停|
|audit / shutdown|超时取消、黑名单、空池、原件截断、进程残留、身份错配与地图核验|
|adapters|方法表和限额、合成 ROS、原 WFD / ME / 参数门禁|
|CLI|全量与两场景干跑、自检、进度与汇总，不产生运行身份|

## 最终结果

|项目|结果与证据|
|---|---|
|身份与分组|PASS。test_matrix 检查 96+96 个编号不重合、每起点四个位置及 12 个有向邻接对，改种子被拒绝|
|断点与恢复|PASS。test_partial、test_recovery_success、test_double、test_retry_and_outcomes 拒绝半写、二次冷失败和摘要变更，完整回执不再入队|
|异常分层|PASS。test_no_action、test_no_retry_after_attempt、test_early_timeout、test_hang、test_loss、test_observer、test_residual 覆盖动作不明、早报超时、容器超时、丢数、截断及残留|
|正反例和采集|PASS。历史轨迹、原始异常边界、伪空池、未知终态、退出信号、迟落盘、RPC 和合成边界回归。主终点与黑名单分开|
|适配器|PASS。test_profile 用临时方法表覆盖门控和上限，test_timeout_through_entry 穿过 episode.main、Stop 与清理，隔离服务及模拟导航回归|
|入口自检|PASS。两套原生部署、外部安装、镜像、图形、六起点和批计划。未占用身份|
|真实正式运行|NOT_RUN。等待人工批准，不由历史回放代替|
