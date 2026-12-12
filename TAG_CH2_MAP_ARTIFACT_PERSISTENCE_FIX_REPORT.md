# Map Artifact Persistence Fix Report

修改位置：`scripts/e2/formal_episode_artifacts.py`、`scripts/e2/collect_episode_metrics.py`。

- 重要边界事件继续即时捕获：`first_after_start`、`intermediate_30s`、`intermediate_60s`、`exploration_end`、`return_succeeded`。
- 正常退出写入 `cleanup_final`。
- 没有可信探索结束或返航事件时写入 `terminal_failure_last_valid`，manifest 保持 `NOT_VERIFIED`，不伪造完成状态。
- 增加单份 `rolling_latest`，10 秒有界更新，临时文件后原子替换，保留完整 int8 栅格、Origin、Resolution、Frame、时间戳和 SHA。
- manifest 记录 rolling 写入次数、累计耗时和异常最后有效地图标记。

98302 真实证据：`rolling_latest.write_count=20`，`write_elapsed_ns=155316368`，6 个事件/清理快照全部 PASS；本次 Pilot 总体完成且 Collector 关闭 PASS。
