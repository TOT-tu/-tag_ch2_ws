# TAG_CH2-D-Fix-2.1 阶段报告

## 状态

D-Fix-2.1 已完成。实现范围限定为纯 C++ 在线决策基础模块：冻结决策上下文、来源身份绑定、在线查询预算、在线代价资格、失效隔离以及 DP 预算/缓存执行器。本阶段未实现 D-Fix-2.2/2.3，不派发 NavigateToPose，不新增 Nav2 查询。

## 实现内容

- `FrozenSourceIdentity` 将 run/decision/freeze、联合快照、候选池 session/batch/revision/fingerprint、地图版本、局部参数版本和规划器身份绑定到冻结上下文，并拒绝与候选池元数据不一致的身份。
- `FrozenDecisionContext` 建立 `C_lower` 与 `C_work`；所有关系默认取 D0 统一访问代价，只有经过身份、时间、代价下界和 `B3_CURRENT`/`ONLINE_ESTIMATE` 资格检查的结果才能写入 `C_work`。
- `DecisionContext` 实现 `B_q`、`B_dp`、phase-1 比例预算、准备/周期 deadline 与 refreeze 次数管理；查询提交具有单边尝试门禁，refreeze 保留全局已用预算并重新建立冻结矩阵。
- `DpBudgetExecutor` 提供 baseline、working 和 edge sensitivity 的预算计数与冻结版本/矩阵版本缓存；硬失效上下文返回 `HARD_INVALID`，不会产出可用规划结果。

## 修改文件

- `src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_online_decision.hpp`
- `src/tag_ch2_path_refinement/src/tag_ch2_online_decision.cpp`
- `src/tag_ch2_path_refinement/test/test_tag_ch2_online_decision.cpp`
- `src/tag_ch2_path_refinement/CMakeLists.txt`
- `TAG_CH2_D_FIX_2_1_REPORT.md`

## 测试与证据

证据类型：`STATIC_REVIEW`、`SYNTHETIC_TEST`；无 `REAL_ROS_VERIFIED`。

在 `autonomous-exploration-benchmark:jazzy-harmonic` 容器中，以探索器仓库只读构建消息接口后执行：

```bash
colcon build --packages-select tag_ch2_path_refinement tag_ch2_ros_adapter \
  --build-base <temporary> --install-base <temporary> \
  --cmake-args -DBUILD_TESTING=ON
colcon test --packages-select tag_ch2_path_refinement tag_ch2_ros_adapter \
  --build-base <temporary> --install-base <temporary> \
  --event-handlers console_direct+
```

结果：算法包 12/12、ROS 适配包 5/5 通过；新增 `test_tag_ch2_online_decision` 通过。覆盖冻结/重冻结、多维身份不一致、查询与 DP 预算耗尽、在线代价写入/撤销、缓存命中、硬失效和统一代价下界。构建仅报告既有测试中的 dangling-reference/unused-function 警告，无本阶段新增错误。

本地非 ROS 环境另行确认 `tag_ch2_path_refinement` 可独立构建并通过专项测试；缺少 `nav2_msgs` 时未将该环境结果冒充完整 ROS 验证。

## CLOSEOUT-1 返工摘要

本轮补齐了旧冻结上下文的 run/decision/freeze 三重身份门禁；旧冻结不能提交查询、启动新 DP 或读取 baseline 缓存。`refreeze_decision()` 现在要求新的候选池 snapshot，且同 session 时 batch 严格递增、跨 session 时 session 必须变化，并核对候选池 `parameter_version`。

DP 新计算在当前冻结身份、硬失效和 `cycle_deadline` 检查通过后才允许启动；过期缓存仅能作为受控历史缓存命中，不绕过身份检查。`C_work` 与 admission 代价采用实际 double 值比较，epsilon 仅保留下界和 DP 数值比较用途。缓存键补充 run/decision、horizon 和统一代价配置字段。

新增专项覆盖旧冻结隔离、复用旧候选池拒绝、新合法 batch 成功、周期期限、epsilon 内实际数值变化和参数版本不一致；D-Fix-2.2/2.3 仍未实施。

## 未解决问题与边界

真实机器人地图、真实 Nav2 planner 查询、在线预算实测和 NavigateToPose 尚未验证，保持 `NOT_VERIFIED`。D-Fix-2.2 的查询策略、D-Fix-2.3 的规划决策/目标派发仍待后续阶段；本模块不把未经严格认证的数据标记为 `VERIFIED`。
