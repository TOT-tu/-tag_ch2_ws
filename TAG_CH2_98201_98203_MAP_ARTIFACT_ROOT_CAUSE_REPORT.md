# 98201—98203 Map Artifact Root-Cause Report

## 事实核对

上一轮报告把三组地图归档描述为缺失，这一判断不成立。直接读取原始目录后：

- 98201：`metrics/full_map_artifacts/artifact_manifest.json` 为 `PASS`，6 个快照、TF 配对 PASS。
- 98202：manifest 存在，`first_after_start` 与 `cleanup_final` 已写入；因异常恢复停止没有 `exploration_end`、`return_succeeded`、30s/60s 快照，状态为 `NOT_VERIFIED`。
- 98203：manifest 为 `PASS`，6 个快照、TF 配对 PASS。

## 第一处可证实故障

原始地图并没有在 Collector 层丢失。真实证据显示 Collector 收到有效 `/map`、执行 `flush()`、写出 `int8.gz + JSON metadata + numeric_tf_samples.json`。98202 的差异是探索没有产生可信结束/返航事件，因此不能伪造正常结束快照。

三组没有 `coverage_evaluation.json` 的直接原因是 Runner 在容器删除后用 `set -e` 执行失败的 `docker inspect` 作为“容器不存在”探针，脚本在后置评价前退出。该问题已修复为条件探针；真实 Pilot 98302 不能因事后修复而补跑，后置 ROI 评价仍按 NOT_VERIFIED 记录。

## Q7—Q10

- Q7：不是没有收到地图，也不是没有 Flush；主要是后置 Runner 未到达评价，以及 98202 缺少正常结束边界。
- Q8：本轮已保留事件快照、正常关闭补充快照、异常 `terminal_failure_last_valid` 和有界 `rolling_latest`。
- Q9：离线无损恢复与 SHA 校验测试 PASS；98302 6 个完整快照 manifest PASS。
- Q10：异常 Collector 测试 PASS；异常路径不会把最后有效地图标为 exploration_end。
