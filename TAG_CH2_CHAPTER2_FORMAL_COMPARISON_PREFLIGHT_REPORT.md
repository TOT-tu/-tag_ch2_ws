# TAG_CH2-CH2-FORMAL-COMPARISON-PREFLIGHT-AND-COVERAGE-REFERENCE

## 结论与证据等级

`OFFLINE_PREFLIGHT_COMPLETE`（离线准备及无 Gazebo 生产调用链已验证）；`FORMAL_EPISODE_AUTHORIZED=false`。本轮没有启动 Gazebo/Bookstore、Explorer 或任何 Planner/Navigate Action。正式比较准入仍为 `NOT_VERIFIED`。最先需要解决的准入门禁是 `REFERENCE_REGION_NOT_VERIFIED`，同时必须补齐本报告列出的现场采集和配准条件。本报告不把 78002 Shadow 诊断运行当作正式样本。

## A：用户运行配置档案

`TAG_CH2_Ours已验证Bookstore运行配置与复现档案_V1.0_20261212.md` 与用户原件、远端完整文件 SHA-256 一致：`9524988cdee448db62ab9b338fcdcde9b1059302356d1deb7935df74be85e2cd`。独立提交及已推送 SHA `e0917e59254dcbe5f12eb4bc025fbb7689fa3f5d`，远端 GitHub 文件完整回读已核对，未用摘要代替。档案所记四次 Episode、成功配置和限制只作为历史依据。

## B：固定参考区域

使用冻结世界 SHA `ff40af6491f64be438fbf6d40298d981ef7a5f5ffb7f4489aeee00d885121498`，真实 SDF 的 95 个碰撞对象、48 个唯一 SDF/网格资源、Nav2 足迹、S1 位姿和 0.05 米网格生成离线候选。世界原点 `(-8.85,-8.30)` 米，354×332 格；保守圆形足迹半径 0.3406888371 米。墙体、门、橱窗共同限定外部；四邻域 S1 可达。候选 **39,522 格 / 98.805 平方米**，掩膜 NPZ SHA `37c8503ab57541ac998af8d273955089242ed8819a7f019cd3e1009f1567e3b2`。PNG 和完整资源 SHA 见参考 JSON，视觉检查显示主通道和书架障碍位置合理。

资格为 `BOOKSTORE_COVERAGE_REFERENCE_NOT_VERIFIED`：包围盒是保守二维代理，尚未反证其是否错误排除可通行区域。冻结镜像内 48 个 SDF/碰撞资源与宿主逐项 SHA 一致；只读镜像审计原件 `/home/robot/TAG_CH2_FORMAL_PREFLIGHT_RESOURCE_AUDIT.json` SHA `2213ed6d3469abe125149634cbd67590f7cf904beda880ce50a50a3aa92d949b`。**98.805 平方米是可复算候选值，不是已核准正式分母。** 不得以此计算已认证正式覆盖率。详细算法与限制见 `TAG_CH2_BOOKSTORE_COVERAGE_REFERENCE_CONTRACT_V1.md`。

世界→map 使用二维刚体 `p_map=Rp_world+t`，预冻结合成门禁为四区域分散非共线固定结构、无镜像/缩放、正反 P95 ≤0.10 米且各区域最大残差 ≤0.10 米。已验证门禁和覆盖率计算的合成正反例。78002 S1→S0 两张 SLAM 地图相对旋转约 25.405°，不是世界→map 真值；旧世界墙网格→S1 的 P95 约 0.301 米且部署网格身份缺失，故真实配准资格 `NOT_VERIFIED`。不能直接比较 S0/S1 地图栅格下标或按最终覆盖率挑变换。

## C：统一 S1、Endgame off 入口

新增 `scripts/e2/run_ch2_formal_bookstore.sh`，以命名参数选择 `--algorithm heuristic|ours --start S1 --endgame off`，共享唯一 Capture→E2→E1 链、Bookstore Spawn 覆盖、Persistent 生命周期、Readiness、生产参数门禁、Stop/Cleanup。主机静态门禁核查双仓 SHA、E2/YAML/世界/起点 SHA、配对参数和生产期望参数；Run ID 使用已有持久登记器，证据目录和 sidecar 不得覆盖。部署二进制用独立冻结源码 checkout `e2df99342c441cccd83447fdaa145c56776c05e1` 及对应 Debug Manifest；当前文档/脚本 HEAD `e0917e59254dcbe5f12eb4bc025fbb7689fa3f5d` 与生产源码的差异限于文档和离线脚本，不能冒充二进制 SHA。

Heuristic：`HEURISTIC_DP_ONLINE`、`heuristic_dp`、M12/K8/Bq0/Bdp32/alpha0.4、Lightweight false、Endgame off。Ours：`TWO_STAGE_OURS_ONLINE`、`two_stage_ours`、M12/K8/Bq3/Bdp32/alpha0.4、Lightweight true、Endgame off。两份 Explorer YAML 仅策略字段不同；Ours 风险×敏感性引导的两阶段 Planner 查询与 Lightweight 非认证结果接纳属于完整在线实现差异，正式比较不能单独归因风险×敏感性排序。Runner 参数 `--seed 42` 写入静态身份，但当前仿真器随机种子应用证据 `NOT_VERIFIED`；不得称已控制仿真随机性。

最终命名参数 Heuristic 79013、Ours 79015 均返回 0：E2 `PREFLIGHT_ONLY`，E1 实际被调用且 `preflight=PASS`，Capture 退出 0，ROS 启动和 Action 提交 0，Docker 删除后不存在。当前镜像现场直接查询 RMW 为 `rmw_fastrtps_cpp`；配置 RMW 未显式设置，二者单独记录。两次预检在容器内生成相同 S1 Spawn 四字段，原始 Benchmark 启动文件未改。早期位置参数预检 79011/79012、首轮命名参数 79014 也分别成功；累计预检容器 5、Benchmark 0、Start 0、Action 0、正式 Episode 0。79015 是正式模式硬门禁改动后针对受影响入口的复测。正式模式在参考 `reference_admission != PASS` 时于 Docker 创建前返回 `FORMAL_REFERENCE_NOT_ADMITTED`，已用反例验证；即使未来参考字段改为 PASS，本版本仍以 `FORMAL_EVIDENCE_GATE_NOT_IMPLEMENTED` 阻断真实启动，不能通过手改 JSON 绕过数据采集资格。仓库外原件位置和 SHA 见测试证据文件。

G0：冻结历史/当前镜像和配置对照已保存；G1：无 Gazebo 预检无需图形启动，真实 X11 现场资格 `NOT_RUN`；G2：Debug Manifest、冻结双仓源码及容器 RMW 已核对，正式进程身份仍待现场；G3–G7：`NOT_RUN_BY_CONTRACT`；G8：仅预检容器退出/删除已核对，真实 Stop/Action 闭合仍待正式合同。E1 生产参数门禁的期望构造已测试；实际 `prestart_parameter_readback.json` 和 `prestart_start_gate_audit.json` 必须在未来 Start 前由运行中 ROS 参数服务生成，本轮 `NOT_RUN`。

## D：统一指标与缺口

两算法复用相同 E1/E2/Capture 记录和指标合同：仿真 `/clock` 与 `/odom` 的探索/返航/总时间和距离、边界事件、Decision/Planner/Navigation 追踪、Stop/Cleanup。Nav2 状态 5（CANCELED）与 Explorer 距离阈值完成分开，不能计 Nav2 SUCCEEDED；状态 6 为 ABORTED。对缺日志或缺现场记录的指标记 `NOT_VERIFIED`，不填零。

**尚未具备正式地图质量采集资格。** 当前 `collect_episode_metrics.py` 仅保留最后 `/map` 消息于进程内，并在退出结果中写地图几何及已知格数；没有输出完整最终 OccupancyGrid 数据、初/中快照、独立 Gazebo 初始实体位姿回读、数值 TF/世界→map 或终止后剩余合法前沿。此缺口不能由现有 `coverage_percent=NOT_MEASURED` 或 78002 旧地图补齐。当前配准/覆盖工具是离线独立模块，尚未接入正式 Episode 数据采集与资格判定。未来两组必须在同一预注册口径下实现并现场验证这些记录，控制采样开销。

## 回答合同 Q1–Q10

1. **Q1** 档案已提交推送且远端全文 SHA 与原件一致。
2. **Q2** 已生成 S1 静态候选区域；正式参考资格 `NOT_VERIFIED`，原因见 B。
3. **Q3** 实算候选分母 39,522 格 / 98.805 平方米；认证分母当前没有。
4. **Q4** S0/S1 地图方向不同；先用独立世界→map 刚体变换映射世界参考格中心，再采样地图，不能比较原始下标。
5. **Q5** 门禁逻辑有合成验证；没有可信真实 world→map，现场资格 `NOT_VERIFIED`。
6. **Q6** 共用入口两组固定同一 S1，静态和无 Gazebo Spawn 覆盖均通过；真实实体姿态回读未运行。
7. **Q7** 两组主机入口与生产参数期望均为 Endgame off；现场 ROS 参数回读未运行。
8. **Q8** Bq 0/3、Lightweight false/true、策略和风险×敏感性两阶段查询机制不同，其余预注册配置相同。
9. **Q9** 共用生产链的无 Gazebo部分通过；现场 G3–G8 尚未执行，不能称完整现场准入。
10. **Q10** 不能进入正式 Bookstore 对照。首要方法学阻断为参考区域未认证；完整地图/TF/实体位姿采集和现场世界→map 资格也未具备。下一阶段唯一建议：`TAG_CH2-CH2-COVERAGE-TRUTH-AND-FORMAL-EVIDENCE-GATE-CLOSEOUT`，先离线精化并认证分母、补齐共用采集与配准资格，再由新合同授权任何正式 Episode。

`RUNTIME_DEPENDENCY_GIT_COVERAGE=PASS`：本轮新增的正式主机入口、静态门禁、覆盖工具、专项测试、参考 JSON/NPZ/PNG、合同和报告均在 Algorithm 仓库明确暂存/提交；既有 Capture/E2/E1/Spawn/身份登记器均由基准 Git 跟踪，Explorer 未改。仓库外保留冻结 Docker 镜像、Benchmark 世界/模型、Debug 部署、只读冻结源码副本和预检原始日志，版本与 SHA 已记录。`git diff --cached --check` 为 0；与本轮无关的五个原有未跟踪文件未暂存。

交付 Skill 源路径 `/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`，实际路径 `/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`，两者内容 SHA-256 `1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`；已完整读取并应用，策略标记 `TAG_CH2_DELIVERY_EVIDENCE_POLICY_V1`/`TAG_CH2_ACCEPTANCE_INTEGRITY_POLICY_V1` 存在。运行时自动激活机制 `UNVERIFIED`，本次由显式读取执行。

`ACCEPTANCE_EVIDENCE_INTEGRITY`：`PASS`（仅指本轮允许的阴性结论与证据相符）。15 项专项测试声明只限代码/静态/无 Gazebo 预检；真实参考资格、地图配准、数据采集和正式 Episode 明确未通过，绝不解释为正式运行资格。
