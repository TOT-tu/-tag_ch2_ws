# TAG_CH2 C3-2.2-C2-G3 首次真实 Action 失败报告

## 结论

首次运行 batch `5fdc76d2-d600-4e84-b423-b1d2b082a935` 的关系 `0 -> 1`（`query_id=1`）确实提交了一次真实 `ComputePathToPose`。Nav2 返回 `SUCCEEDED`，原始 audit 记录 119 个路径点、`L2_QUERY_VALID` 和参考代价 `2.9872943066643423`，查询后两次 H0 读取均恢复一致。

该运行没有形成正式 Attempt。Execution Proof 在读取算法仓库 Git 身份时因容器只读挂载目录的所有权不同而触发 Git `dubious ownership`，Coordinator 报告：

```text
RUNTIME_EVIDENCE_INCOMPLETE: algorithm Git identity unavailable
```

Ledger 只包含 `BATCH_CREATED`、`QUERY_INTENT`、`QUERY_SUBMISSION_OBSERVED`、`BATCH_STOPPED`，没有 `ATTEMPT_COMMITTED`；最终为 `RECOVERY_REQUIRED=true`、`BATCH_COMPLETED=false`。ROS 清理及Docker清理均为PASS，但容器因证据闭环失败返回1。

原始证据目录保持只读：

```text
/home/robot/TAG_CH2_C3_2_2_C2_G3_ACTION_VERIFY_20261121
```

本任务没有恢复、补写或修改该batch。修复后再次计算下列11个文件的摘要，与任务开始时的清单逐项一致。

## 关键文件 SHA-256

| 证据 | SHA-256 |
|---|---|
| `batch_ledger.jsonl` | `541d0a2f5dfefbc8f920e6e2827a7ed922fb7ba83293ddccf067811436f8bb89` |
| `batch_manifest.json` | `ba46504aad368f94acf56a8e21da521d91934cc7dc7994d34b5871cc220edbf0` |
| `controlled_query_audit.json` | `abb1777006e4ad9e4e0d27b5e1fc0521f020cbc1c103baf207cbdcc6b11c7909` |
| `controlled_request.json` | `8b5b8197f3f98cbaab4d5dc3409e3f216483fd2897b2d76c7cea122307d3fccb` |
| `pre_query_qualification.json` | `d8af3bdebdd33675492877367b4034d9533cb2b1e0d90b500d2f65cf865d22f4` |
| `probe.log` | `8a47afbf41e8e3d976f20b022bfcab2cc78d32ce1b9e57f6d2f208ece1ac8077` |
| `preflight_result.json` | `ebff25042e47ef5ed088e44a3290ca9508d8a325ecbeb83a9eb74a43f33d917f` |
| `cleanup_audit.json` | `d5f26e59fabef2a33c909de39ec83b13500c47e506212906106f2ac8a8f6da65` |
| `execution.log` | `d7cb4c2b86c865f16372edd21404b68a68e27414a35ebb9c5a98266fb28ef33a` |
| `deployment_identity.json` | `6b8d69994e8a62e3374df113b43a01842801428339e4408d97b31db5a173e71d` |
| `container_state.json` | `387097bb1babd52b2f95a1013b233530dd29ca67c46ab66a80548d00924b6530` |

清单文件保存在：

```text
/home/robot/TAG_CH2_C3_2_2_C2_G3_RECOVERY_FIX_1_VERIFY_20261121/first_failure_inventory.json
```

该失败样本只能说明真实Action成功而正式来源证明失败，不能登记为正式参考代价或授予任何L3资格。
