# TAG_CH2-D-Fix-1-CLOSEOUT-1

## 结论

D-Fix-1 返工已完成。Jazzy Docker 环境中当前源码构建成功，在线资格专项测试及受影响
B2/B3 合成回归全部通过。探索器仓库、B3 Action 生命周期、超时取消、单在途约束、STALE
门控、统一代价和 A4 DP 均未修改。

## 环境与历史失败

- Docker：autonomous-exploration-benchmark:jazzy-harmonic
- digest：sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59
- ROS：2 Jazzy；nav2_msgs 可解析（此前 B3 报告记录版本 1.3.13）
- 探索器源码只读挂载，参考 revision 43c2d60...
- 初版宿主机失败是 ROS Humble 缺少 nav2_msgs，以及旧二进制要求 GLIBCXX_3.4.32/GLIBC_2.38；
  未修改项目依赖或宿主系统。

## 修复

- 三时刻 FullCurrencyObservation 检查统一拒绝硬失效、INDETERMINATE 和缺失来源；仅 occupancy
  内容变化可保留在线近似。
- build_planner_observation() 绑定同一请求、原始 Action 执行和 B3 门控结果，独立验证路径、
  error code、统一代价、诊断代价及身份。
- query identity 必须完整且非零/非空；跨 freeze、端点、候选来源和规划器配置不一致拒绝。
- 补齐规范化候选端点、机器人起点、source/target 编号和 frame 比较。
- JSON 完整保存身份、版本、关系和配置；64 位字段使用字符串，字符串进行 JSON 转义。
- 风险与代价默认年龄为 0.5 秒；缺少地图或候选安全返回 UNAVAILABLE。

## 测试结果

证据等级：SYNTHETIC_TEST。

- tag_ch2_ros_adapter：5/5 通过：online_admission、map_snapshot、joint_snapshot、
  planner_query_contract、query_diagnostics。
- tag_ch2_path_refinement：test_tag_ch2_cost_model 1/1 通过。
- 覆盖 online estimate、raw Costmap 硬失效、三时刻失效、身份缺失/零值绕过、Action 失败、
  年龄过期、大于 2^53 的 JSON 身份和转义字符串。

REAL_ROS_VERIFIED：本次未运行真实 bookstore 查询或 NavigateToPose，标记为 NOT_VERIFIED。

## 剩余问题

OI-02、OI-05、OI-09 保持 OPEN；严格地图同源认证、A4/DP 接入和动态实验样本不在本返工范围。
D-Fix-2 仍需处理真实在线适配的决策集成边界。

## 验收状态

满足本次返工的构建、专项合成测试、受影响回归和资格判定修复条件；完成后停止等待源码验收。
