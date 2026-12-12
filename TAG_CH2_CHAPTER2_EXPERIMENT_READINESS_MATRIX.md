# 第二章正式 Heuristic/Ours 对照实验准入矩阵

状态：`NOT_VERIFIED`，当前**不准入正式对照运行**。本轮完成只读配置审查和指标合同，没有新 ROS/Bookstore Episode。`PASS` 只表示列明的静态或既有真实证据范围，不自动扩展为未来正式运行的现场资格。

|准入项|状态|实际证据与剩余条件|
|---|---|---|
|当前 Ours 核心算法冻结|PASS|78002 生产 Algorithm `e2df99342c441cccd83447fdaa145c56776c05e1`、Explorer `11bf6c2a542d05c924d1902e1e72588f9932ece2`；本轮无生产修改。正式 Episode 仍须确认部署/嵌入 SHA。|
|Lightweight 生产版本冻结|PASS|78002 Ours 读回 true，有 4 次非认证估计输出；Heuristic 设计关闭。|
|Endgame 默认关闭|PASS（静态）|E2 Runner 和 Explorer 生产默认 `off`；正式 Heuristic/Ours 现场回读均尚未执行。|
|Heuristic 配置确定|PASS（静态）|E2 配置 Bq=0、M12/K8/Bdp32、策略 YAML `heuristic_dp`；当前冻结部署下的正式参数回读 `NOT_VERIFIED`。|
|Ours 配置确定|PASS（静态及 78002 部分实测）|Bq3、Bdp32、M12/K8/alpha.4、Lightweight true；78002 Endgame=Shadow，正式 off 回读 `NOT_VERIFIED`。|
|场景和共同起点确定|PASS（配置）|冻结 Bookstore 世界 SHA 与 S1 Pose；Heuristic/Ours 同起点正式 Spawn 回读 `NOT_VERIFIED`。|
|统一覆盖率指标确定|NOT_VERIFIED|公式和采集合同已制定；世界坐标 `Ω_ref` 掩膜、固定分母及世界→map 配准门禁尚未用碰撞几何实现/独立核验。|
|导航终态统计统一|PASS（定义）|统一 Action UUID、终态与 Explorer 原因关联；两组正式入口的同口径落地仍须 Preflight 验证。|
|实验数据采集入口统一|NOT_VERIFIED|现有多起点封装仅允许 Shadow/Active，缺两组共用 S1、Endgame off 的正式主机入口及其 G0–G8/清理验证。|
|源码及容器身份可追溯|PASS（78002）|镜像/Manifest/回读机制和 78002 原件完整；未来两组 Episode 各自需冻结并回读身份。|
|独立 Episode 清理机制可用|PASS（78002）|该 Episode 已 Stop/Cleanup；未来两组独立运行的隔离身份与清理需各自现场核验。|
|同部署 Heuristic 现场资格|NOT_VERIFIED|没有本轮或 78002 同一冻结部署下的 Heuristic 正式参数回读与完整 Episode；旧工程 Pilot 不可替代。|

**唯一推荐的下一阶段任务：`CH2-FORMAL-COMPARISON-PREFLIGHT-AND-COVERAGE-REFERENCE`。** 先离线冻结 Bookstore 世界参考区域与覆盖率分母，准备共用 S1、Endgame off 的两算法正式运行入口和采集/资格门禁，做无 Gazebo Preflight；然后由新的正式实验合同决定样本数、随机种子和交错顺序。可以建议按相同起点/种子配对并平衡算法运行顺序，但本轮不启动任何正式实验。

75001/76002/78002 的工程结果不能直接合并为公平性能对照：78002 请求明确 `DIAGNOSTIC_ONLY`、`formal_episode_admission=NOT_ADMITTED`，且启用了 Shadow。若下一阶段获批正式同起点对照，Heuristic 需要新的独立 Bookstore Episode；Ours 也需要 Endgame off 的独立正式 Episode。
