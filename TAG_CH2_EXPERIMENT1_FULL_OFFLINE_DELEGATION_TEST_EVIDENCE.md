# Full Offline Delegation Test Evidence

测试标记：`OFFLINE_DELEGATION_INTEGRATION_TEST`、`SYNTHETIC_TEST`。绝不是 `REAL_ROS_VERIFIED`。

生产调用链为：Experiment1 Runner → deployment identity → separate reservation → old C1 `build_parser()/validate_args()` → controlled child stub → truthful return/counter extraction。新增测试直接调用 `execute_real_capture(..., command_runner=controlled_child)`；stub 返回 23，不创建任何真实子进程。

实际通过的覆盖项：合法委托、合法身份预留、K=8 参数传递、`DISTINCT_CANDIDATE_BATCH_FIRST_SUCCESS` 的生产配置链、旧 C1 参数合同、身份错误在 Start 前拒绝、child 异常退出如实保留、零 Problem 的工程成功分类、单 Problem 适配路径由既有严格 loader 测试覆盖、归档不覆盖、plan 不占用正式目录/run、未授权入口返回 3 且不调用 ROS/Gazebo。

结果：Experiment1 全部相关 Python 测试 `32/32 PASS`；P0 专项 `10/10 PASS`，并在同一轮中完成生产直接委托覆盖。本轮真实计数全为 0。

失败的 child 结果为 `C1_RUNNER_FAILED`, `returncode=23`；formal attempt root 保持不存在；reservation 保留，避免相同身份重用。该结果没有被改写成成功。
