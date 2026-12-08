# Raw Costmap Observer P0 concurrency audit

状态：`PASS_WITH_LIMITATION`

## 修复结论

- `enqueue()` 现在只读取不可变 CostRecord 的 O(1) 元数据和 cell_count，使用估算字节数完成队列/预算准入；`serialize_cost()`、SHA-256、临时文件写入和原子 rename 均在 worker 中执行。
- 事件序号在入队锁内分配，文件身份包含 run、session 摘要、decision、batch、freeze 和事件序号；observer 重建不会因相同身份静默覆盖，已有目标会记录 `filename_conflicts`。
- Episode 预算由共享 `RawCostmapPairObserverEpisodeBudget` 管理，生产节点在整个运行中复用 observer/budget。单记录 256 KiB、Episode 2 MiB、队列 8 条均真实执行。
- Currency 配对改为使用 `FullCurrencyObservation` 携带的 frozen/current immutable CostRecord，不再在 `record_currency_locked()` 中二次读取 `MapSnapshotStore`。
- 写入使用 `.tmp` 文件、flush、长度校验和 rename；失败不会生成 `COMPLETE` pair。

## 实际测试

`CMAKE_BUILD_TYPE=Debug`，`NDEBUG` 未定义。

- `test_tag_ch2_raw_costmap_pair_observer`：PASS；覆盖跨 observer Episode 预算、同身份冲突、4 线程并发 16 事件、队列/记录限制、完整 pair、flush。
- `test_tag_ch2_online_admission`：PASS；断言 Currency observation 携带 frozen/current CostRecord 且版本一致。
- `test_tag_ch2_real_decision_oracle`：PASS。
- `test_tag_ch2_deterministic_ros_chain`：PASS。
- 并发性能样本 40 次：enqueue median 1 us，P95 11 us，最大 21 us；worker 写入 40 条。
- ThreadSanitizer：`NOT_RUN`。当前 Jazzy workspace 没有预配置 TSan 构建；并发压力测试已实际执行，但不宣称 TSan 级别证明。

## 范围限制

原始真实 Pilot 使用的是修复前 SHA `8e87eee31f2216167ba43609c637153f64c65b3f`；本修复只获得离线/确定性 ROS 证据。本轮合同禁止新 Bookstore，因此不存在修复后的真实 ROS 复测结论。
