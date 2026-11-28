# TAG_CH2-E1-ONLINE-CONTROL-AND-OBSERVABILITY-FIX

## 状态

INCOMPLETE（开发中，尚未正式交付）

本阶段没有启动 Docker、Bookstore、Gazebo、Explorer、ROS Service 或任何
ComputePathToPose/NavigateToPose Action。E1 真实集成状态仍为 INCOMPLETE。

## F1--F6

| 项目 | 状态 | 实现/证据 |
|---|---|---|
| F1 Currency 诊断 | IMPLEMENTED / OFFLINE_NOT_BUILT | RealRosCurrencyDiagnostic 绑定 session/batch/decision/freeze 身份；在线 trace 使用生产 write_currency_diagnostics_json，保留 full 状态、原因、版本和截断信息。ROS adapter 未在本机编译。 |
| F2 有界重决策 | IMPLEMENTED / SYNTHETIC_TEST_SOURCE_ONLY | Explorer core 为每个导航机会限制最多 2 次决策请求；取消不重置计数，合法目标实际派发后才结束机会；清理未确认进入安全停止。 |
| F3 最终 DP 审计 | IMPLEMENTED / SYNTHETIC_TEST | DecisionResult 记录最终 DP 是否执行、输入矩阵 revision、确定性 digest 和缓存复用；无效路径不生成虚假 DP 记录。 |
| F4 决策—目标关联 | IMPLEMENTED / RUNTIME_NOT_VERIFIED | Explorer 记录 dispatch ID、真实 NavigateToPose goal UUID 及终态日志；旧回调仍由 dispatch ID 过滤。未进行真实 Action。 |
| F5 身份/清理 | IMPLEMENTED / STATIC_REVIEW | runner 在启动后生成 Explorer 与 TAG_CH2 实际进程 inventory，并校验唯一进程；可选 Git checkout 会核对实际 revision；未启动真实进程。 |
| F6 R1 勘误 | COMPLETE | 已先行提交 329c2e1；修正 refreeze、Planner/B3 和重决策统计，未修改原始 R1 证据。 |

## 关键修改

- 算法仓库：tag_ch2_decision_cycle.hpp/.cpp、tag_ch2_real_decision_oracle.hpp/.cpp、
  tag_ch2_online_decision_node.cpp、tag_ch2_real_decision_probe.cpp、
  tag_ch2_real_decision_probe_support.hpp、adapter CMake、scripts/e1/run_e1_online.sh。
- 探索器仓库：frontier_explorer_core.hpp、frontier_explorer_core_dispatch.cpp、
  frontier_explorer_node.hpp/.cpp、test_control_service_and_idle.cpp。
- TAG_CH2_OPEN_ISSUES.md 新增 OI-10，标记真实在线复核仍待授权。

## 测试矩阵

| 测试 | 实际命令 | 结果 | 证据 |
|---|---|---|---|
| F3/T3 decision-cycle 现有及新增断言 | colcon --log-base /tmp/tag_ch2_e1_log2 build --build-base /tmp/tag_ch2_e1_build2 --install-base /tmp/tag_ch2_e1_install2 --packages-select tag_ch2_path_refinement --cmake-args -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON | PASS | /tmp/tag_ch2_e1_log2 |
| 核心 CTest 16 项 | ctest --test-dir /tmp/tag_ch2_e1_build2/tag_ch2_path_refinement --output-on-failure | 16/16 PASS | CTest 输出；Debug 构建未定义 NDEBUG |
| F2 bounded redecision | Explorer test_control_service_and_idle.cpp 新增测试 | NOT_RUN | 需要 Jazzy/Explorer ROS 构建环境，本机无 /opt/ros/jazzy |
| F1 Oracle/adapter | ROS adapter 受影响 CTest | NOT_RUN | 需要 Jazzy 容器；本任务禁止启动 Docker |
| F4 UUID/Action | 真实 Nav2 Action | NOT_AUTHORIZED_NOT_EXECUTED | 合同明确为 0 次 |
| F5 runner | bash -n scripts/e1/run_e1_online.sh | PASS | shell 静态检查 |

NDEBUG：核心 Debug compile_commands.json 未定义；ROS adapter/Explorer 本轮未生成
新 Debug 编译数据库，因此不宣称其断言有效。

## 依赖覆盖

RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS。算法本阶段入口、源码、测试、runner 和报告已纳入提交 a2478f3；Explorer 本阶段入口、源码及测试已纳入提交 04ac2f8。外部 Jazzy/Docker 依赖身份记录于环境文档。
本阶段新增生产源码、测试和 runner 均位于对应 Git 仓库；Docker/Jazzy、Nav2
系统库属于外部依赖，版本和复现边界记录在 TAG_CH2_BUILD_ENV.md 与
TAG_CH2_ROS_RUNTIME_GUIDE.md。大型 R1 原始日志仍留在仓库外。

## 未关闭问题

1. 本机缺少 Jazzy ROS 依赖，无法运行 F1/F2/F4/F5 的 ROS adapter/Explorer 编译回归。
2. 未执行真实环境，进程身份、部署产物、goal UUID 及安全清理仍为 RUNTIME_NOT_VERIFIED。
3. Currency 底层字段诊断已接入同次观察，但尚未通过真实运行复核。

因此本报告不能标记 COMPLETE_PENDING_GPT_REVIEW，不具备进入新的真实 E1
运行或后续阶段的条件。

## Git 检查点

算法仓库 main：a2478f3（已推送 origin/main）。
探索器仓库 tag-ch2-dev：04ac2f8（已推送 origin/tag-ch2-dev）。
本次为 INCOMPLETE 检查点提交，不代表阶段正式验收完成。
