# Bookstore S1 世界坐标覆盖参考：离线候选合同 V1

任务：`TAG_CH2-CH2-FORMAL-COMPARISON-PREFLIGHT-AND-COVERAGE-REFERENCE`。证据等级：`STATIC_GEOMETRY_DIAGNOSTIC`。正式参考资格：`REFERENCE_REGION_NOT_VERIFIED`。

## 固定输入和算法

- 世界：Benchmark `simulation/worlds/bookstore/bookstore.world`，SHA-256 `ff40af6491f64be438fbf6d40298d981ef7a5f5ffb7f4489aeee00d885121498`；本地只读仓库 HEAD `9dbf7bd869a9da5571c1b004a652e4b7988f348b`。
- 脚本从 SDF 包含的 95 个碰撞对象读取模型与 Collada 网格；参考 JSON 记录 48 个唯一 SDF/碰撞资源的路径和 SHA。冻结 Jazzy 镜像内以只读 Python 审计同一 48 个资源，逐项 SHA 完全一致；原始审计 `/home/robot/TAG_CH2_FORMAL_PREFLIGHT_RESOURCE_AUDIT.json` 的 SHA-256 为 `2213ed6d3469abe125149634cbd67590f7cf904beda880ce50a50a3aa92d949b`。墙体网格、`DoorB_01_001`、`ShopWindow_01_001` 共同围出室内，单独墙体网格存在真实开口，不能直接用墙体一个模型闭合。
- 足迹取 Nav2 `navigation.yaml` 的 `[[0.22,0.19],[0.22,-0.19],[-0.22,-0.19],[-0.22,0.19]]` 米及 0.01 米 padding；另加 0.04 米静态安全间隙。用覆盖足迹所有朝向的半径 `sqrt(0.22²+0.19²)+0.01+0.04=0.3406888371` 米圆盘膨胀碰撞区。
- 世界网格分辨率 0.05 米，原点 `(-8.85,-8.30)` 米，宽 354、高 332。碰撞高度筛选 0.08–0.55 米。先以墙/门/窗分离外部，再投影其余静态碰撞包围盒并膨胀，从固定 S1 `(-4.956198621824216,5.530404044356381)` 米做四邻域连通搜索。生成器为 `scripts/e2/bookstore_coverage_reference.py`；不读取任何 SLAM 地图来决定分母。

## 当前计算结果与资格

室内 77,083 格；足迹膨胀后 S1 可达候选 39,522 格，候选面积 **98.805 平方米**，其它可通行连通块 0。机器掩膜为 `TAG_CH2_BOOKSTORE_S1_REFERENCE_MASK_V1.npz`，人工图为同名前缀 `.png`，坐标与摘要见 `TAG_CH2_BOOKSTORE_S1_REFERENCE_REGION_V1.json`。两算法若未来准入，应使用同一已冻结参考掩膜，不得按单次探索范围缩小。

**39,522 格目前仅是离线候选分母，不是已核准正式覆盖率分母。** 原因：通用 Collada 包围盒投影可保守排除真实可通行空间；当前未对每个物体做足迹通行反证。须通过独立几何/通行验证后才可把 `reference_admission` 改为 `PASS`，并重新生成/冻结摘要；不得修改状态字段制造通过。正式主机入口在 `reference_admission != PASS` 时于 Docker 创建前拒绝 `--real-execution-authorized`，且本版本保留独立的数据采集资格硬阻断。

## 覆盖率和地图配准

未来每个 Episode 需保存完整最终 OccupancyGrid 的 frame、stamp、origin 位姿、resolution、宽高、全部 data 和 SHA。经已核准二维刚体变换 `p_map = R p_world+t` 后，参考格中心落入地图格且值 0–100 时记已知；`−1` 记未知，地图外单列。覆盖率为已知格数 / 已核准固定参考格数，剩余未知面积为 `(分母−已知)×0.0025` 平方米。参考自由区映射为占据/不确定（预注册值 ≥50）须单列异常，不能等同正确自由空间。

配准只允许二维刚体，无镜像/缩放；需至少四个空间区域的分散非共线固定结构，正反向 P95 残差均 ≤0.10 米，各区域最大残差 ≤0.10 米，并保存输入、旋转、平移、分区残差和人工叠图。阈值在正式样本前冻结。`registration_gate()` 与 `coverage()` 已用合成正反例验证，**还没有任何真实 Episode 获得 world→map 配准资格**。78002 的 S1→S0 配准是两张 SLAM 地图的相对关系，不能代替世界真值；此前世界墙网格→S1 的 P95 约 0.301 米、部署网格 SHA 缺失，故旧变换继续 `NOT_VERIFIED`。

数据或参考资格缺失时，覆盖率与未知面积均为 `NOT_VERIFIED`，不填 0，也不使用 SLAM 地图矩形或栅格下标作分母。世界真值只用于离线指标计算，不进入在线探索决策。
