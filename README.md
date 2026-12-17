# TAG_CH2 移动机器人未知环境自主探索

本仓维护硕士论文第二章的 C++17 算法、ROS 2 Jazzy 适配器和实验工具。当前开发分支为 `feature/ch2-v6-clean-rolling-exploration`。导航执行由[配套 Explorer](https://github.com/TOT-tu/frontier_exploration_ros2_tagch2/tree/feature/ch2-v6-clean-rolling-exploration)承担。

## 从这里开始

- [方法、版本与实验状态](TAG_CH2_V6_METHOD_AND_EXPERIMENTS.md) 列出当前配置、拟做消融和证据边界。
- [开发规范](AGENTS.md)、[构建环境](TAG_CH2_BUILD_ENV.md) 和 [真实运行指南](TAG_CH2_ROS_RUNTIME_GUIDE.md) 分别说明修改、构建和运行条件。
- [交付规则](.agents/skills/tag-ch2-delivery/SKILL.md) 仅在用户授权交付时使用。

## 代码入口

| 位置 | 用途 |
|---|---|
| [核心](src/tag_ch2_path_refinement/src) | 候选裁剪、规划代价矩阵、最大可行视距、首目标评分。沿用历史包名 |
| [ROS 适配](src/tag_ch2_ros_adapter/src/tag_ch2_online_decision_node.cpp) | 解析节点参数、接收请求、发布决策和审计记录 |
| [Bookstore 入口](scripts/e2/run_ch2_formal_bookstore.sh) | 配置、版本及运行身份检查，串接 E2 和 E1 |
| [启动前参数门禁](scripts/e1/prestart_parameter_gate.py) | 按方法区分 Explorer 和决策节点的参数合同 |

## 核心离线构建

后续所有 C++ 编译任务限制最大并发数为 2，colcon 使用 sequential 执行器，包内设置 CMAKE_BUILD_PARALLEL_LEVEL=2 和 MAKEFLAGS=-j2。必须确保限制实际传入 Docker 容器内部，禁止同时执行多套构建。

```bash
export CMAKE_BUILD_PARALLEL_LEVEL=2 MAKEFLAGS=-j2
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_core_debug -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build/tag_ch2_core_debug --parallel 2
ctest --test-dir build/tag_ch2_core_debug --output-on-failure
```

使用断言的测试需核对实际编译参数未定义 NDEBUG。Adapter 还需要当前 Explorer 消息与 Jazzy 隔离环境。仿真须另行授权。

## License status

Both ROS package manifests currently declare `Apache-2.0`. A repository-level
license file has not been added because ownership and authorization for the
workspace as a whole still require explicit confirmation. Existing third-party
attribution must be preserved; no source in this repository should be treated
as newly relicensed solely because of the manifest declarations.
