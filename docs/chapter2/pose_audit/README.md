# 第二章绘图位姿只读审计

inventory.csv 覆盖 162 个正式编号，selected 标识 V6.56a 的 35 个唯一绘图编号。原件根目录为 ~/TAG_CH2_V{650,653,655}/runs/<run_id>/episode。inspect_pose.py 依赖本机原件和原始 V656 论文 ZIP，仅在本目录写派生 CSV。未生成连续 map_pose.csv。

- tf_anchors.csv 为 metrics/full_map_artifacts/numeric_tf_samples.json 阶段快照。map_odom_s、odom_base_s 为两条 TF 各自时间，skew_s 为前者减后者。tx、ty 和 tf_yaw_rad 为 map←odom 变换。approx_map_x/y 与 approx_yaw_rad 直接合成该对异时变换，仅供定位检查。exact_odom_tf_xy_error_m 是相同纳秒时刻 /odom 与 odom←base_footprint 平移的欧氏差，未匹配留空。快照标签可能复用同一时刻。不得将相邻快照直连作为实际路径。
- bt_starts.csv 从 benchmark.log 的 Begin navigating from current location 读取当前坐标，不取目标坐标。log_time_s 为日志时间，不能与仿真时间直接相减。坐标精度约 0.01 m，未记录朝向。导航配置 bt_navigator.global_frame 为 map，日志行不含帧标识。cell_if_map 为按此解释后的落点。
- static_check.csv 对原包 odom.csv 的每个采样点用对应 frame 的单个 map←odom 快照叠加。三表的栅格检查均按原点、朝向和分辨率取所在格，0 自由，100 占据，−1 未知，越界单列。650013 采用失败末图，其余为探索末图。仅核查点中心，不代表机器人足迹、扫掠路径或物理碰撞。统计含返航和静止重复帧，不是受影响路程比例。
- 轨迹绘图建议采用无底图的 /odom 相对轨迹，或地图上仅标导航起始点、阶段位置与编号。不要将轨迹吸附至自由格，也不要把稀疏点拟合路径标注为观测真值。原始统计按既定里程计口径引用。

## 离线回放报告

下载 [CH2_POSE_AUDIT.zip](CH2_POSE_AUDIT.zip) 获取四个 CSV 和脚本。在持有三个原始 runs 目录的机器上，将 v656a 的原 ZIP 放在用户主目录 TAG_CH2_V656_THESIS_BUNDLE 下（仅保留该 ZIP），复制 inspect_pose.py 到空目录并执行 python3 -B inspect_pose.py。原始版本对应 V6.56 证据 8716365383b27fee87b75aaba1024389de6e1436。使用标准库，未调用仿真。

- A1 原件回放 PASS，退出 0。162 局 124839 条反馈无 current_pose，35 局有 20916 条。无连续世界真值或 map 轨迹。
- A2 栅格复核 PASS。35 局 243 个阶段样本、341 个导航起始点按说明落于自由格。终局变换叠加后 711 个采样点落入占据格。650016 在 54 仿真秒的同戳里程计与 TF 平移差 1.368 m。仅供诊断。
- A3 复算四张 CSV 与原 ZIP 逐字节 cmp 一致，退出 0。README 为 REPORT_SUMMARY，证据见 ZIP 内对应 CSV。仅离线数据核查，未改动历史统计。正式入口 inspect_pose.py 已纳入提交，原始实验目录保持外置。

RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS

ACCEPTANCE_EVIDENCE_INTEGRITY: PASS
