# Experiment1 部署身份验证报告

`validate_deployment_identity()` 是 fail-closed 的独立验证器，输出 old-C1 兼容的 `overall_configuration_match`、`checks`、`explorer_parameter_validation`，但这些字段全部由实际检查结果计算，不由调用方手写。

检查项包括 Algorithm/Explorer Git revision、Explorer/Control/Exporter/params/benchmark launch/world 的实际 SHA-256、可信 deployment probe 中的 image ID 与实际 RMW、probe 中双仓 SHA，以及 C1 runner/loader/exporter launch/configuration identity。没有 probe 的 image/RMW 保持 `NOT_VERIFIED`；离线 controlled mock 不升级为现场 PASS。

负例已实际覆盖：缺 probe、错误文件 SHA、缺 image expected value、错误 configuration ID、旧 C4 结构误送和 Experiment1 结构缺字段。所有负例在 Start 前拒绝。正例是受控 identity probe，仅证明验证器逻辑，证据类型为 `SYNTHETIC_TEST`，不是 `REAL_ROS_VERIFIED`。

当前部署现场 image ID、现场 RMW、真实二进制所在运行容器和输出 UID/GID 本轮没有查询，均为 `NOT_VERIFIED`，留给下一次授权的 G0-G8。`P0_DEPLOYMENT_IDENTITY_VERIFICATION=PASS` 指验证合同与 fail-closed 行为已通过，不表示现场身份已认证。
