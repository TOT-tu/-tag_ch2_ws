# 第二章建议用图

以下 T 代表 01_tables，G 代表 03_plot_trajectories_and_maps。场景分别分面，固定方法配色。原表 JDA 图例写 J-DA。展示种子散点与分母，不从典型轨迹反推总体效应。

1. **四方法任务完成与配准敏感性**。T/v654_rates.csv。横轴 method（O12、JDA、ME、WFD），纵轴 success_rate、first_rate，旁图 reg20_rate 和 reg15_rate，乘 100 转百分数。标出每组 n=12。强调 Bookstore WFD 无成功局及配准阈值影响。
2. **路线与全程效率**。T/v654_runs.csv 筛选主实验与 endpoint=PASS，横轴方法，纵轴分别为 explore_distance_m 和 total_time_s，展示原始点与中位数。空组留缺。用 T/v652_pairs.csv、T/v652_tests.csv 加 J-DA−O12 配对差及均差区间，标注 Corridor 的时间代价。
3. **典型路径与地图配准**。G/trajectory_index.csv 选 panel=comparison，按 folder 读取 odom.csv、exploration_end.json、exploration_end.int8.gz 和 alignment.json。横纵轴为世界 x、y（m），等比例；B2-N3 与 C0-N3 对比主路线，B2-N1 作对照。C2-N2 叠加 T/v654_stalls.csv 的目标（须按目标所属 map 坐标变换），标明取消点是目标。配准插图标出 12 个窗口和 ROI 轮廓。C1-N1 的 650013 若入图须标超时，使用索引 frame 指向的失败末图。
4. **内部消融的配对效应**。T/v654_pairs.csv 与 T/v654_tests.csv。横轴左减右均差，纵轴 contrast，里程、全程、reverse120 分面，不共用单位。显示零线、95% 均差区间、holm_scene24 与 rb。方向组有缩短趋势，联合 DA 存在场景差异，校正后无显著优势。
5. **规划规模的效率与计算开销**。T/v656_paired.csv、T/v656_summary.csv。横轴按 M2H2、M4H4、M6H4、M8H6 排序，纵轴分面显示 explore_distance_m、total_time_s、queries、matrix_pct。按 block 连三条种子线。G/trajectory_index.csv 选 panel=sensitivity 可加 B2-N2、C1-N1 路线插图。S2 的最短路线与最短时间分属不同档位。
6. **有效候选与实际步长**。T/v656_rounds.csv 和 T/v656_summary.csv。横轴 config，纵轴 truncated_pct、clamped_pct、shortened_pct，分别标全轮次和求解轮次分母。辅图以 valid 为横轴、horizon 为纵轴，限 solved=1。突出限幅 63 次与不可行降阶 0 次的区别。

## 栅格和轨迹解码

- folder 是压缩包根目录下的相对路径。按 frame 取同名 JSON 及 .int8.gz。gzip 解压后为 signed int8，按 (height,width) 行优先，−1 未知，0 自由，100 占据。原点在左下，栅格中心为 origin_position_xyz 加上 origin_orientation_xyzw 旋转后的 ((列+0.5)×resolution_m,(行+0.5)×resolution_m)。禁止将图像上方当成第零行。
- alignment.json 中 world_to_map_yaw_tx_ty 为 θ,tx,ty。世界点转地图用 R(θ)p+t，反向用 R(−θ)(p−t)。G/bookstore.uint8.gz、G/corridor.uint8.gz 按同名 JSON 的 shape 解压，1 为世界 ROI，origin、resolution 同样按格心解释。windows 的 center_m 在世界系，accepted 沿用原 0.15 m 窗口判断；主标准请用 observed 和 reference 均 ≥5、双向 P95 均 ≤0.20 m。registration 为主标准汇总。
- odom.csv 是 odom 坐标。近似叠加到单局末图时，用 sample.map_to_odom 中的四元数 rotation_xyzw 和 translation_xyz 作 p_map=R p_odom+t，再逆变换至世界系。该刚体快照无法复原全时段 SLAM 修正。跨方法比较也可统一采用初始 world_start_xyz 与 world_start_yaw 锚定的相对里程计示意，并在图注明示。两种方式不要混用。
- 仿真时间每 0.125 s 桶取首个真实帧、保留每段末样本，不插值。探索含结束边界，之后至返航成功为 return。失败局 650013 仅含从开始至最后可见里程计的观测。分段线型区分，正式里程和折返引用原表，禁止由降采样曲线重算替代。
