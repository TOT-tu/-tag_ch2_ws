# TAG_CH2-E2-PILOT-PRESTART-EVIDENCE-PERMISSION-FIX

状态：`COMPLETE_PENDING_GPT_REVIEW`

## 1. 根因

历史 `run_e1_online.sh` 通过 `os.open(..., O_CREAT|O_APPEND, 0o600)` 创建
`runner_exit_diagnostics.jsonl`。Docker 运行用户为 root，bind mount 将文件显示为
宿主 `root:root` 0600；宿主证据采集用户无法读取。`capture_e2_runner.py` 原先直接
调用 `path.read_bytes()`，不可读文件会抛出 `PermissionError`，且没有把证据采集失败
与 Runner 原始退出码分离记录。

## 2. 最小修复

仅修改 `scripts/e2/capture_e2_runner.py`：

- 从 bind-mounted evidence parent 的实际 stat 获取宿主 UID/GID；支持显式环境覆盖，
  不硬编码 1000。
- 子进程继承证据所有者身份；Runner 完成后仅对当前 run 目录执行非递归越界安全的
  regular-file/directory ownership export，拒绝 symlink；保持文件内容和事件顺序不变。
- 生成 `evidence_owner_identity.json`、`evidence_export_status.json` 和
  `runtime_environment_fingerprint.json`。
- Manifest 对文件状态区分 `PRESENT_AND_READABLE`、`INACCESSIBLE`、
  `NOT_PRODUCED`，不可读时不伪造 SHA。
- 保存 Runner 原始退出码；即使证据导出失败，`e2_exit_code` 仍保持真实值，并将
  `evidence_capture_status=FAIL`。

没有修改 Docker 运行用户、镜像、RMW/DDS、Nav2、SLAM、Gazebo、Explorer 或算法。

## 3. 受控验证

使用冻结 Jazzy 镜像创建临时容器，只运行 `capture_e2_runner.py` fixture；未启动
Benchmark/Gazebo/Nav2/SLAM/Explorer，Action 数为 0。容器内 root 创建日志，宿主
UID/GID 1000:1000 成功读取，SHA 与 Manifest 一致，容器已自动删除。

通过的专项测试：

- `python3 scripts/e2/test_capture_e2_runner.py`：7/7 PASS；
- `python3 scripts/e1/test_runner_exit_diagnostics.py`：7/7 PASS；
- `python3 -m py_compile scripts/e2/capture_e2_runner.py`：PASS；
- `bash -n scripts/e1/run_e1_online.sh scripts/e2/run_e2_experiment.sh`：PASS；
- `git diff --check`：PASS；
- 受控 Docker permission-positive fixture：PASS，宿主可读、SHA一致、无仿真节点。

反例覆盖：不可读文件分类为 `INACCESSIBLE` 且无虚假 SHA；缺失文件为
`NOT_PRODUCED`；Runner 返回 37 且证据导出失败时仍保留 37，并标记
`EVIDENCE_CAPTURE_FAILURE`；要求 runtime fingerprint 但 RMW 查询失败时返回 78
并阻断；RMW 查询失败时为 `ACTUAL_RMW=NOT_VERIFIED`。

## 4. RMW 与运行指纹

受控 Jazzy 容器实际得到 `rmw_fastrtps_cpp`。生产 capture 入口现在在实际运行环境
中写入 ROS distro、Domain、LOCALHOST、RMW 环境变量、实际 RMW、镜像/源码身份（若
由运行环境提供）、容器 UID/GID、宿主证据 UID/GID及输出目录。历史 R01—R03 的 RMW
仍为 `NOT_VERIFIED`，不回填历史证据。

## 5. 边界与后续准入

本轮 Bookstore、Gazebo、Nav2、SLAM、Explorer、Start、ComputePathToPose、
NavigateToPose 均为 0。历史原始证据未修改。未来正式 Pilot 必须先确认输出目录权限、
UID/GID映射、实际 RMW 和 runtime fingerprint；若关键日志仍不可读，
`PILOT_EVIDENCE_ADMISSION=FAIL`。

本轮生产修复提交：`b0e9955c35af2a7e63b0d68a46c1c456e15a70a3`，算法远程 `origin/main`
已回读相同 SHA。受控证据仓库最终提交：`dc248e55ebf2bd6cf874ed5598a587fb5b352082`，
远程 `origin/main` 已回读相同 SHA。Explorer 未修改。

继续保持：`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`COVERAGE_REFERENCE=NOT_VERIFIED`、
`DATASET_ADMISSION=NOT_GRANTED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。生产入口和测试均为仓库内脚本；镜像作为
外部依赖，其 ID和复现条件已记录。两个历史 E1 未跟踪文件未纳入提交。
