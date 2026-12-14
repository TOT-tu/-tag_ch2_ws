# TAG_CH2 Paper Alignment Contract Addendum V1

本补充协议适用于 `TAG_CH2-PAPER-FIRST-ALGORITHM-ALIGNMENT-V1`，不删除或削弱 `TAG_CH2_D0_TECHNICAL_CONTRACT.md`。若最新论文规则与旧两阶段实现语义冲突，采用以下兼容边界：

1. `LEGACY_TWO_STAGE_OURS_V1` 保留旧 `PHASE1_SEQUENCE_PREFIX` 语义和历史输出身份，只用于回归与历史复现，不得被改名为论文新策略。
2. 新论文分层规则使用独立身份 `PAPER_LAYERED_OURS_V2` 和独立输出目录。新策略不得覆盖 800 条旧策略记录或 2080 条历史记录。
3. 统一代价配置必须具有可序列化身份。历史 `gain_exponent=0,sensor_range=0` 与在线 `gain_exponent=1.0,sensor_range=1.5` 不得互相冒充。
4. 缺失风险不是有效零风险。新策略只能把它作为显式缺失状态处理；旧入口中已有的零占位语义仅作为 legacy 历史行为保留，不得用来证明论文方法。
5. 只有带有候选、快照、端点、Planner 执行和清理证据的明确可信 `EXPLICIT_UNREACHABLE` 才能把对应关系置为不可达。TIMEOUT、SERVICE_ERROR、STALE 或身份不完整结果不得推导不可达。
6. `B3_CURRENT`、普通估计和诊断结果的证据级别必须保持可区分；任何 Raw/地图变化下的非认证结果不得升级为严格当前性或严格最优性。
7. 本任务只允许离线和受控宿主构建测试；不授权 Gazebo、Explorer、真实 Nav2、Start、Action 或新科研 Episode。

