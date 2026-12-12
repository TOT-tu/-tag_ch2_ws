# TAG_CH2 Experiment 1：Corridor 离线 Preflight

结论：`PARTIAL`，明确原因：`CORRIDOR_START_NOT_VERIFIED`。

核对结果：

| 项目 | 结果 |
|---|---|
| world | `/home/robot/autonomous-exploration-demo-benchmark/simulation/worlds/corridor/corridor.world` 存在，SHA 匹配 `2b52a0ad88202c2f2b72f39a9101340ae9b9443c4245356c7a2c6ea11a5c07de` |
| benchmark launch | 通用 `/home/robot/autonomous-exploration-demo-benchmark/launch.sh` 存在，SHA 匹配 `8813cea52654d9c1c880886f18f6007addbf59a55d0bdce9c29f7862dc829fdb` |
| 起点身份 | 缺失，配置为 `null` |
| 候选 M 分布 | 未验证 |
| 当前部署/启动身份 | 未验证 |
| 真实启动 | 0 |

实际命令：

```text
scripts/experiment1/run_experiment1_capture.sh \
  --offline-preflight --scene corridor --output /tmp/e1_corridor_preflight_final.json
```

输出 `status=PARTIAL`，不是失败伪装成通过。Corridor 不能因 world 文件存在而获得真实采集资格，也不能在本任务中自动补充起点或启动仿真。
