# TAG_CH2-D-Fix-3.3-B-CLOSEOUT-1 报告

状态：COMPLETE（源码、专项测试、Debug 门禁均完成；真实 bookstore/Nav2 仍未验证）

## 修复内容

- C1：`RealRosDecisionOracle` 新增与仿真时钟解耦的 `refreeze_input_generation_`。一次候选/地图输入只允许一次构建尝试；失败后仅在 occupancy、raw costmap、候选批次或时间重置等相关输入变化时唤醒重试。失败构建不消耗外部可见 freeze ID。新增 C1-T1 覆盖“无地图失败→地图恢复→单次重试”，既有 B4/B5 作为 C1-T2 安全退出回归。
- C2：`DecisionResult::final_matrix_revision` 记录最终冻结矩阵版本；生产审计同时保留历史最后一次 cost update 的 freeze/revision 字段。查询 trace、cost update trace、Action 诊断现在通过共享序列化辅助函数输出完整 freeze、快照、批次和 edge 身份。
- JSON：`write_query_trace_json`、`write_cost_update_trace_json`、`write_action_identity_json` 位于 `tag_ch2_real_decision_probe_support.hpp`，生产节点与测试共用；严格 Python `json.load(parse_constant=reject_constant)` 检查跨冻结证据及 null/整数/布尔语义。

## 验收证据

使用镜像 `autonomous-exploration-benchmark:jazzy-harmonic`（`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`），Jazzy Debug、`BUILD_TESTING=ON`、`NDEBUG` 检查通过。未启动真实 bookstore，也未发送真实 Nav2 Action。

专项 `test_tag_ch2_real_refreeze` 实际通过 B1、B2、B3、B4、B5、C1-T1、C2-T1、C2-T2；结构化证据文件为门禁构建目录中的 `tag_ch2_dfix_3_3_b_cases.json`、`tag_ch2_dfix_3_3_b_cross_freeze.json` 和 `tag_ch2_c2_audit.json`。

门禁命令及结果：

```text
bash scripts/verification/verify_stage.sh --stage dfix_3_3_b
PASS: 10/10 required CTest, 8/8 required cases
结果：/tmp/tag_ch2_verification/dfix_3_3_b/20261113T160908Z-160674/verification_result.json

bash scripts/verification/verify_stage.sh --stage dfix_3_3_a
PASS: 8/8 required CTest, 10/10 required cases
结果：/tmp/tag_ch2_verification/dfix_3_3_a/20261113T161101Z-164462/verification_result.json
```

C2-T1 的跨冻结同一 edge 身份、C2-T2 的“最终冻结 revision 与最后历史更新 revision 分离”以及严格 JSON 解析均由 `test_tag_ch2_refreeze_trace_json` 实际验证。旧 B1-B5 行为保持通过。

## 未验证边界

严格地图同源、真实 Nav2 ComputePathToPose 和真实 bookstore 在线闭环仍为 `NOT_VERIFIED`；OI-05/OI-09 保持 OPEN。本阶段不进入 D-Fix-3.3-C 或新的真实实验。

## 交付文件

源码、测试、门禁清单和本报告均在算法仓库；探索器仓库未修改。提交 SHA 以最终 Git 交付回复为准。
