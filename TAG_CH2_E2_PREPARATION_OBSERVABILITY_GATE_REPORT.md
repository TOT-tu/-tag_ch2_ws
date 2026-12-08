# TAG_CH2-E2 Preparation Observability Gate Report

任务：`TAG_CH2-E2-OURS-PREPARATION-OBSERVABILITY-GATE-AND-BOOKSTORE-DIAGNOSTIC-PILOT`

本报告只结算 Stage A。状态：`PREPARATION_OBSERVABILITY_GATE=PASS`；Stage B 真实 Bookstore 尚未启动。

## 身份与范围

- Algorithm source/test HEAD：`ec1fdc5b560655d30dd93b86606d6e67dd9273bf`
- Explorer source：`ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5`
- Image：`autonomous-exploration-benchmark:jazzy-harmonic`
- Image digest：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- Build：Jazzy Debug；compile database 未发现 `NDEBUG`
- C4 Fixture：只读挂载 `/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115`

本阶段只修改 Raw Costmap Observer、Observer 测试和确定性 ROS 测试入口。未修改 Currency 资格、安全判定、恢复预算、Nav2、Preemption、Risk/Sensitivity、Phase 1/2 或 DP。

## 实现结论

Observer 现在将 Currency 事件元数据与完整 Payload 分层保存。相同 Episode 中，同一 Frozen/Current 不可变 CostRecord 身份只预留一次完整 Payload；重复 Preparation/Terminal 事件仍各自保留 JSON 事件。如果身份不一致、记录缺失、队列/字节预算不足或 Payload 复用文件不可用，事件保留明确拒绝原因，不标记伪造的 `COMPLETE_RAW_COSTMAP_PAIR`。事件文件采用临时文件、长度检查和独占 hard-link，避免覆盖。

## 强制测试与证据

| 要求 | 正式入口/实现 | 实际断言与结果 | 证据范围 |
|---|---|---|---|
| A-T1..A-T4,A-T7..A-T16,A-T18 | `test_tag_ch2_raw_costmap_pair_observer` | 配对、重复复用、A-B-A、容量/队列、缺失记录、几何不兼容、跨 Run、事件写失败均 PASS | `src/tag_ch2_ros_adapter/test/test_tag_ch2_raw_costmap_pair_observer.cpp`；最终 CTest 28/28 |
| A-T5/A-T6 | `test_tag_ch2_six_consecutive_currency_recovery` | 真实生产 OnlineDecisionNode→Explorer 请求链六次 `INPUT_REFRESH_REQUIRED`，随后 `EXPLORATION_RECOVERY_EXHAUSTED:INPUT_REFRESH_COUNT_LIMIT`，无后续导航 dispatch，PASS | `src/tag_ch2_ros_adapter/test/test_tag_ch2_deterministic_ros_chain.cpp`；CTest #17 |
| A-T17 | 同一确定性 ROS Chain，Observer ON/OFF | 业务摘要字段逐项一致，`SEMANTIC_DIFF_COUNT=0`；ON 7 文件、OFF 5 文件，差异仅诊断输出 | ON `/tmp/tag_ch2_ab_on_final2.m73Xbl`，OFF `/tmp/tag_ch2_ab_off_final2.olDPiC`，日志 `/tmp/tag_ch2_ab_on_log2.EkYZhz`、`/tmp/tag_ch2_ab_off_log2.JM9d1q` |
| 回归 | Jazzy Debug 隔离构建 | ROS Adapter 28/28、Path Refinement 16/16、Explorer 11/11 PASS；C4 Fixture 测试通过 | `/tmp/tag_ch2_preparation_obs.BgukWo/build`；实际命令见本报告复现段 |

Observer 性能样本（40 次 enqueue，16×4 Raw Costmap）：median `3 us`，P95 `12 us`，max `35 us`；worker 总写入 `1,030,773 ns`；queue high watermark `39`；written/reserved `246/246 bytes`；queue、record、episode、write failure drops 均为 `0`。该结果是确定性 Observer 测试，不等同于真实长期运行零开销。

## 复现命令

在镜像 `autonomous-exploration-benchmark:jazzy-harmonic` 中，源码只读挂载 Algorithm/Explorer，构建临时工作区并执行：

```text
colcon build --executor sequential --packages-up-to tag_ch2_ros_adapter \
  --cmake-args -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DTAG_CH2_BUILD_SOURCE_REVISION_OVERRIDE=ec1fdc5b560655d30dd93b86606d6e67dd9273bf \
  -DTAG_CH2_EXPECTED_EXPLORER_SOURCE_REVISION=ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5 \
  -DFRONTIER_EXPLORATION_SOURCE_REVISION_OVERRIDE=ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5
ctest --test-dir build/tag_ch2_ros_adapter --output-on-failure
ctest --test-dir build/tag_ch2_path_refinement --output-on-failure
ctest --test-dir build/frontier_exploration_ros2 --output-on-failure
```

## 交付完整性

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本阶段新增/修改的生产 Observer、测试和 CMake 接线均已纳入 Git；Docker、ROS Jazzy、C4 Fixture 属于外部依赖，身份和只读挂载条件已记录。大型构建日志和原始 ROS 数据留在仓库外。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`（Stage A scope）。

Stage B 尚未开始，因此真实参数服务、Persistent Readiness、Bookstore Preflight、唯一 Explorer Start、真实 Ours 参与、Action 终态和 Cleanup 均为 `NOT_RUN`，不能由本报告推断。
