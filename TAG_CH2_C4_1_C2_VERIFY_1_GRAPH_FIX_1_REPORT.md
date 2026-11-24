# TAG_CH2-C4-1-C2-VERIFY-1-GRAPH-FIX-1 报告

状态：`C4_1_C2_GRAPH_FIX_1_IMPLEMENTED_AND_OFFLINE_TESTED`（等待 GPT 审查；真实 Graph 仍 `NEEDS_ONLINE_VALIDATION`）

基准：算法 `62d1647040f8f3311799412ce4f1ce40a588070e`，探索器 `37db975e0ec26cba504a194b0d5dad2a22d6d012`。

## 修复内容

- `GraphObservationStatus` 新增 `GRAPH_SOURCE_METADATA_PENDING`。唯一 Publisher 的 topic type、Reliability、Durability 和完整 GID 必须匹配；节点名/命名空间仅在精确 `_NODE_NAME_UNKNOWN_` / `_NODE_NAMESPACE_UNKNOWN_` 标记下进入暂态。明确字符串冲突、任一 GID/QoS/type差异、重复 Publisher 和 Service 身份冲突保持 fatal 拒绝。
- 新增共同 `graph_observation_is_fatal()` 与 `graph_observation_status_text()`，确认模块、controlled query probe 和 passive graph probe 使用同一分类语义。暂态不计入稳定观察；暂态会重置稳定累计；总期限仍为 3000 ms、间隔 50 ms、至少 2 次且间隔 100 ms。
- controlled query probe 在 H0 成功后、一次性 Permit 消费前增加最终 Graph 严格复核；`GRAPH_SOURCE_METADATA_PENDING` 永远不能通过提交门禁。H0、Planner ACTIVE、起点有效性和 Permit 一次性消费均保留。
- Audit 继续保留 Publisher 六字段、GID、服务计数和观察记录，并补充最终观察状态/元数据暂态计数所需的确认结果字段。没有新增 Action 重试或 ROS 操作。

## GF-T1—GF-T6

实际命令：

```bash
c++ -std=c++17 -Wall -Wextra -Wpedantic \
  -Isrc/tag_ch2_ros_adapter/include \
  src/tag_ch2_ros_adapter/src/tag_ch2_graph_confirmation.cpp \
  src/tag_ch2_ros_adapter/test/test_tag_ch2_graph_confirmation.cpp \
  -o /tmp/tag_ch2_graph_fix_build/test_graph_confirmation
/tmp/tag_ch2_graph_fix_build/test_graph_confirmation
```

| 测试 | 结果 | 证据 |
|---|---|---|
| GF-T1 历史未知状态后恢复 | PASS | SYNTHETIC_TEST |
| GF-T2 暂态直到期限及超期观察排除 | PASS | SYNTHETIC_TEST |
| GF-T3 明确冲突立即拒绝且不可恢复 | PASS | SYNTHETIC_TEST |
| GF-T4 部分元数据未知及稳定性重置 | PASS | SYNTHETIC_TEST |
| GF-T5 最终提交门禁 | PASS | SYNTHETIC_TEST + STATIC_REVIEW |
| GF-T6 原有 Graph confirmation 回归 | PASS | SYNTHETIC_TEST |

原有 F-T1—F-T6 同一可执行文件中全部 PASS。宿主机可用 ROS 为 Humble，未使用 Jazzy；因此完整 controlled query probe 和 passive graph discovery probe 的 ROS 构建本阶段标记 `NOT_RUN`，不将其写成已构建通过。没有启动新 Docker、ROS、Nav2、Explorer 或 Action。

## 历史证据与遗留问题

原始 DIAG-2 文件只读摘要核验成功，三份 SHA 保持：

- `controlled_query_audit.json`：`b15a3df25d3c5175afceaff9a68f848d1d60cf2118c2fc09ebfc71b36d09ba0c`
- `pre_query_qualification.json`：`22f435fef456de492751b8837bfebd4d6255943d685ba3600aaa7ec289d90980`
- `controlled_request.json`：`6c5c27b03999e0e75ec52799ddcd4fec2fb8472bf0f5a3180b0808fccb23e46d`

原始证据未修改。`TAG_CH2_OPEN_ISSUES.md` 新增 B-OPEN-1 至 B-OPEN-3，均保持 `OPEN`；C4-3-A 的 A-OPEN 项也保持不变。Graph 根因仍为 `ROOT_CAUSE_NOT_DETERMINED`，本次合成恢复不证明真实 DDS 延迟问题已解决。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（本阶段正式依赖为已跟踪 C++、测试、报告和台账；完整 ROS probe 构建边界明确为 NOT_RUN）。
