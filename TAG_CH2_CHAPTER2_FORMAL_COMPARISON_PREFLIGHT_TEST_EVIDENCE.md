# CH2 正式对照 Preflight 测试证据

任务：`TAG_CH2-CH2-FORMAL-COMPARISON-PREFLIGHT-AND-COVERAGE-REFERENCE`。开发前已建立逐项 `NOT_RUN` 矩阵；下表为执行后状态。命令：`python3 -m unittest scripts.e2.test_ch2_formal_preflight -v`，**15/15 PASS**；原始输出另存 `TAG_CH2_CHAPTER2_FORMAL_COMPARISON_TEST_RUN.log`。宿主 Python 3.10/Numpy/Scipy/OpenCV；容器使用冻结 Jazzy 镜像 `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。Algorithm 文档/脚本基准 `e0917e59254dcbe5f12eb4bc025fbb7689fa3f5d`；部署二进制源码 `e2df99342c441cccd83447fdaa145c56776c05e1`；Explorer `11bf6c2a542d05c924d1902e1e72588f9932ece2`。

|ID|生产入口与实际断言|证据等级|状态|
|---|---|---|---|
|A|用户档案及远端全文 SHA-256 均为 `9524988cdee448db62ab9b338fcdcde9b1059302356d1deb7935df74be85e2cd`；独立提交 `e0917e59254dcbe5f12eb4bc025fbb7689fa3f5d`|远端回读|PASS|
|T1|正式入口→静态验证器→生产预启动参数期望器：Ours Bq=3、Lightweight=true、Endgame off，80 项期望|静态/生产期望器|PASS|
|T2|同入口：Heuristic Bq=0、Lightweight=false、Endgame off，80 项期望|静态/生产期望器|PASS|
|T3|E2 配置及两份 Explorer YAML 逐项比较，除策略外完全相同|静态|PASS|
|T4|生产 `prepare_multistart_spawn.prepare()` 在真实 Benchmark Launch/Spawn/World 临时副本上生成并断言 S1 四字段和原件身份|真实资源离线|PASS|
|T5|Ours+heuristic_dp 被静态门禁以 `ALGORITHM_STRATEGY_MISMATCH` 拒绝|门禁负例|PASS|
|T6|错误 Algorithm/Explorer SHA 均以 `SOURCE_SHA_MISMATCH` 拒绝|门禁负例|PASS|
|T7|世界/配置字节改变各以 `FROZEN_RESOURCE_SHA_MISMATCH` 拒绝|门禁负例|PASS|
|T8|生产身份登记器拒绝重复 Run ID；正式主机入口拒绝覆盖已有证据路径|生产负例|PASS|
|T9|正式主机入口→Capture→E2→E1：79013/79015 两组独立预检 `e1_invoked=true`、`preflight=PASS`、ROS/Action 计数 0、退出 0、Docker 已删除；正式模式因参考未准入在创建 Docker 前拒绝；临时副本伪造参考 PASS 后仍由未实现的证据门禁拒绝|无 Gazebo Docker 预检与负例|PASS|
|T10|真实世界/碰撞网格/足迹重复生成相同非空掩膜且不与障碍重叠，39,522 候选格；冻结镜像内 48 个资源逐项 SHA 匹配，伪造审计 SHA 被生成器拒绝|静态几何与只读镜像核对|PASS（生成/资源）；参考准入 NOT_VERIFIED|
|T11|四区域合成刚体通过；镜像、缩放反例拒绝|合成|PASS（逻辑）；真实 world→map NOT_VERIFIED|
|T12|已知自由 2、占据 1、未知 1 得 75%；地图外和假占据单列|合成|PASS|
|T13|整体旋转 0.7 rad 后相同物理覆盖计数一致|合成|PASS|
|T14|变换缺失、配准失败、空掩膜及参考未准入均返回 `NOT_VERIFIED`|合成反例|PASS|
|T15|既有导航终态解析函数：4 成功、5 取消按原因分类、6 失败；取消不计 Nav2 成功|生产解析函数|PASS|

原件：`/home/robot/TAG_CH2_FORMAL_PREFLIGHT_20261212_79013`（Heuristic）和 `..._79015`（Ours 最新脚本）。两份 `episode/preflight_forwarding_status.json` 的 SHA-256：`ff83ffc7dcc53b8349a6b11fa49bfcf2ba37157f868d6bad4a84c7805f79f055`、`a12f57a45634cfd5de57e78d915e9d2388124ab28d2dd0a5f9fc63426a1b66df`。原件含 Docker inspect、Manifest、Capture/E2/E1 退出和清理。累计无 Gazebo 预检容器 5 次（早期位置参数 79011/79012，命名参数 79013/79014，硬门禁改动后 79015），Benchmark 0、Explorer Start 0、Planner/Navigate Action 0、正式 Episode 0。

`RUNTIME_DEPENDENCY_GIT_COVERAGE=PASS`：正式入口及新脚本/配置/测试/小型掩膜/报告均已显式暂存，既有 Capture/E2/E1/Spawn/身份登记器均由基准 Git 跟踪；仓库外只保留明确身份的 Benchmark、Docker、Debug 部署和预检原件。`ACCEPTANCE_EVIDENCE_INTEGRITY=PASS`：测试声明与证据范围一致；正式参考资格和现场实验未被授予 PASS。
