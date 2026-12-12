# TAG_CH2 Experiment 1：Bookstore 离线 Preflight

结论：`PASS（静态文件与离线配置范围）`；真实启动状态：`NOT_VERIFIED`。

配置入口：`scripts/experiment1/config/experiment1_capture_v1.json`。

核对结果：

| 项目 | 结果 |
|---|---|
| world | `/home/robot/autonomous-exploration-demo-benchmark/simulation/worlds/bookstore/bookstore.world` 存在，SHA 匹配 `ff40af6491f64be438fbf6d40298d981ef7a5f5ffb7f4489aeee00d885121498` |
| benchmark launch | `/home/robot/autonomous-exploration-demo-benchmark/launch.sh` 存在，SHA 匹配 `8813cea52654d9c1c880886f18f6007addbf59a55d0bdce9c29f7862dc829fdb` |
| 起点身份 | `BOOKSTORE_S0` 字段存在，但状态为 `HISTORICAL_S0_NOT_CURRENTLY_RUNTIME_VERIFIED` |
| 真实启动 | 0 |
| Explorer Start | 0 |
| Nav2/参考查询 | 0 |

实际命令：

```text
scripts/experiment1/run_experiment1_capture.sh \
  --offline-preflight --scene bookstore --output /tmp/e1_bookstore_preflight_final.json
```

输出 `status=PASS`，所有运行计数为 0。该结果只证明静态输入和离线合同一致，不证明当前 Docker、RMW、Gazebo、Explorer readiness 或 S0 现场身份。真实采集仍需新的授权和完整 G0–G8 门禁。
