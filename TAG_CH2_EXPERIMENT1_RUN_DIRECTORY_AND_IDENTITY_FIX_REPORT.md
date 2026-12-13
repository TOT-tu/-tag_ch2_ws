# Experiment1 运行目录与身份预留修复

## 缺陷与修复

旧路径在调用 C1 前创建 `attempt_root`，而旧 C1 `validate_args()` 要求该目录不存在。现在 `execute_real_capture()` 只在 sibling `.experiment1_identity_reservations/<run>_<episode>` 预留身份，写入 identity manifest 后再把仍不存在的正式目录交给旧 C1。reservation 与 formal attempt 永不共用。

`--plan-real-execution` 使用临时 identity 文件，仅输出占位路径，不创建 reservation、formal attempt 或 runtime_identity 子目录。

## 实际断言

`test_p0_runtime_contract.py` 通过：

- 首次合法旧 C1 参数校验通过，formal root 仍不存在；预先创建后旧 gate 以 `FileExistsError` 拒绝；
- 相同 run/episode 的第二次 reservation 被拒绝；
- reservation 成功但 child 退出后 formal root 仍不存在；
- 受控委托直接调用生产 `execute_real_capture()`，而不是只比较 command 字符串；
- plan 模式输出 `NOT_RESERVED` / `NOT_CREATED`；
- finalize 输出目录使用 `exist_ok=False`，不覆盖已有归档；
- 缺少可信 summary/cleanup 不推导真实计数。

`P0_DIRECTORY_AND_RESERVATION_CONTRACT=PASS`。本轮无真实运行身份分配，无 Gazebo/Explorer Start。
