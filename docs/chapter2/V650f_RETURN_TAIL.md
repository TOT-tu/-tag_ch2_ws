# V6.50f 返航采样尾差

650008 原件位于 ~/TAG_CH2_V650/runs/650008，62 份文件哈希一致，唯一新增 receipt.json 保留原 HOLD 和 40000000 ns WARN。观察器 3932 帧覆盖 19.28 至 491.00 秒，间隔均为 0.12 秒，无倒序。三个仿真边界 21.50、477.83、491.04 秒均通过正式采集器关联，返航有精确同戳样本。7 个终态闭合，首次返航成功，探索 35.11778 m、456.33 s，返航 13.21 s，全程 469.54 s。探索结束 ROI 100%，12 窗配准合格。

仅调整离线验收。探索段须完整覆盖，拒绝倒序。返航事件最多晚于观察器末帧 1 秒，须正式采集器三边界匹配并通过时间关联。保留原里程和转角计算。冻结清单均已纳入版本控制。

|测试|结果|
|---|---|
|scripts/eval49 下 PYTHONPATH=../e1 python3 -B -m unittest test_formal test_batch test_shutdown test_response|38 PASS，含 650008 原件、1 秒边界、越界、倒序、探索不完整及关联失配|
|bash scripts/eval49/check_entry.sh|13 PASS|
|bash scripts/eval49/sandbox.sh|3 PASS|
|python3 -B scripts/e2/test_episode_metric_boundary.py|12 PASS|
