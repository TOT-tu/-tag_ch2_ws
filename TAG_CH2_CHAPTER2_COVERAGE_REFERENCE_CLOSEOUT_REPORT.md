# TAG_CH2 第二章 Bookstore 覆盖参考区 V2

任务：`TAG_CH2-CH2-COVERAGE-REFERENCE-AND-REAL-CALIBRATION-PILOT`。运行前冻结的源码：Algorithm `b522dbb0f48bebe1c75eba7fd97ee79c6085cfac`，Explorer `11bf6c2a542d05c924d1902e1e72588f9932ece2`。

## 物理定义和资格

主口径 `STATIC_INTERIOR_FREE_AREA`：Bookstore 固定墙体围住的内部空间，排除墙和静态障碍物在机器人相关高度的二维投影，不施加机器人中心的足迹膨胀。辅助口径 `ROBOT_CENTER_TRAVERSABLE_S1`：在同一静态障碍物上施加冻结足迹、0.01 m padding、0.04 m 附加安全裕量，取 S1 连通分量。两者均在固定世界坐标、0.05 m 栅格上计算。主口径是环境建图范围，辅助口径是导航可达中心范围，不能互换。

V2 主口径为 **59,221 格 / 148.0525 m²**；辅助口径为 **39,522 格 / 98.805 m²**。V1 的 39,522 格原件未覆盖。相对 V1，主口径新增 19,699 格 / 49.2475 m²，删除 0 格，新增区域主要是墙内障碍物及墙边的机器人足迹膨胀带，而非删去静态障碍物。变更图见 `TAG_CH2_BOOKSTORE_S1_REFERENCE_V2.png` 的橙色区域，逐格差异见同名 NPZ 的 `added_vs_v1`、`removed_vs_v1`。

世界 SHA-256 `ff40af6491f64be438fbf6d40298d981ef7a5f5ffb7f4489aeee00d885121498`；Nav2 配置 SHA-256 `f1d5edf638534b9705b72746e1e8c9ef06092c614d3852a1fa5ee719a3c12237`。生成器从 Bookstore SDF 校验资源 SHA、墙/ShopWindow/DoorB 边界闭合、主要静态障碍物、S1 连通性和足迹来源；生成失败时不会写入认证结果。安全半径预先固定为 `RADIUS`，敏感性只评价辅助口径：半径减少 0.03 m 得 39,929 格，基准 39,522 格，增加 0.03 m 得 36,085 格。主口径不依赖该半径。

**资格：`BOOKSTORE_REFERENCE_REGION_LIMITED`。** 部分复杂 Mesh 仍用保守二维包围盒；其下方或内部可通行空间可能被排除，误差位置以 NPZ 的 `obstacle` 与场景模型对应。当前不能把 148.0525 m² 直接作为无保留的论文正式覆盖率分母，也没有通过探索结果反选区域。V2 的用途是本轮校准及误差分析。

复算：`python3 -m scripts.e2.bookstore_coverage_reference_v2 --world /home/robot/autonomous-exploration-demo-benchmark/simulation/worlds/bookstore/bookstore.world --starts scripts/e2/config/bookstore_multistart_starts.json --navigation /home/robot/autonomous-exploration-demo-benchmark/simulation/Week-7-8-ROS2-Navigation/bme_ros2_navigation/config/navigation.yaml --old-mask TAG_CH2_BOOKSTORE_S1_REFERENCE_MASK_V1.npz --output-prefix TAG_CH2_BOOKSTORE_S1_REFERENCE_V2`。原始固定数值及资源哈希在 `TAG_CH2_BOOKSTORE_S1_REFERENCE_V2.json`。
