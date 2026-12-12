# TAG_CH2 第二章完整地图 Collector 实现

任务：`TAG_CH2-CH2-COVERAGE-REFERENCE-AND-REAL-CALIBRATION-PILOT`。冻结运行源码 `b522dbb0f48bebe1c75eba7fd97ee79c6085cfac`。

## 生产路径

入口 `scripts/e2/run_ch2_formal_bookstore.sh --calibration` 经 `capture_e2_runner.py → run_e2_experiment.sh → run_e1_online.sh` 进入唯一 Bookstore 校准 Episode。E2 请求标记 `execution_class=CALIBRATION_ONLY`、`formal_episode_admission=NOT_ADMITTED`，E1 监视器用 `CALIBRATION_MODE` 观察既有完整探索和返航闭合。正式 `--real-execution-authorized` 原有 `FORMAL_REFERENCE_NOT_ADMITTED` 与 `FORMAL_EVIDENCE_GATE_NOT_IMPLEMENTED` 拦截仍有效。

已有 `collect_episode_metrics.py` 在 ROS Node 内订阅 `/map`、`/tf` 和现有边界事件；`formal_episode_artifacts.py` 只保留首张 Start 后有效地图、有界中间地图、探索终止、返航成功和清理前最终地图，最多六张。`on_map` 进行轻量有效性检查，完整图只在选定回调复制到内存；完整压缩写盘发生于 Collector 退出的 `close()`，避免高频同步写盘。每张 `.int8.gz` 有对应 JSON，含 Run ID、主题、ROS stamp、frame、origin 位姿、分辨率、尺寸、逐字节 SHA、签名身份与采集状态；写盘后再解压复验。`artifact_manifest.json` 保存文件、状态、CPU 时间、峰值 RSS、写盘耗时及字节量。缺图、TF 链缺失/不合时、事件时间差超界、写盘异常均明确 `NOT_VERIFIED`，不填 0% 覆盖率。

数值 TF 文件在各地图采样时间记录 `map→odom`、`odom→base_footprint/base_link` 的 translation、quaternion、ROS stamp、来源及地图 stamp；Start 时另留初始链。没有发布的 `world→map` 记为未验证，离线配准只在 Gazebo 实际初始位姿与 Start TF 的资格满足后推导候选刚体变换，再对固定静态结构分区残差检查，门槛 0.10 m。残差不通过时 `COVERAGE_NOT_VERIFIED`。

Explorer Start 前 E1 在已有 Collector Ready 门禁上增加 `map_ready` 与 `numeric_tf_ready`，随后从 Gazebo Harmonic `/world/default/pose/info` 回读唯一 `mogi_bot` 实体并与 S1 比较；接口、时间或位姿异常均阻止 Start。`default` 是冻结 Bookstore SDF 中的 Gazebo world 名。原有生命周期、参数回读、Stop 与清理链没有放宽。

V2 主参考区与真实地图比较使用 `scripts/e2/evaluate_ch2_calibration_map.py`，变换固定由实际初始姿态及 TF 推导；几何残差与四分区必须通过才能产生诊断覆盖率。参考区仍为 LIMITED 时，即使几何配准通过，也不产出认证覆盖率。真实运行结果另见 Pilot 报告。
