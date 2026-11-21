# TAG_CH2-C4-0 Report

状态：`C4_0_DESIGN_AND_SOURCE_GATE_PASS` / `COMPLETE（正式交付，等待审查）`

## A. C3资格承接

`validate_c3_l3_qualification.py` 已补齐稳定认证字段、执行/生成源码身份、覆盖布尔量、Evidence Index完整来源清单、Verification Report等级与各子门禁的重新计算比较。历史证书 `verifier_source_sha=945e285f2a4afe14d6461f35789938e0b215f3b8` 只要求格式正确且Git对象存在，不与当前复验HEAD混淆。

A-T1—A-T7全部实际通过。日志：`/home/robot/TAG_CH2_C4_0_VERIFY_20261121/certificate_negative_tests.log`，SHA-256 `d1a301b98a979e06ae9328092aea85d6a70b56bdc906afa0ba5c2392836b6e75`。

| Test | Result | Actual rejection/result |
|---|---|---|
| A-T1 | PASS | R3 full => `FULL_EVIDENCE_VERIFIED`, `REFERENCE_DATA_VALID` |
| A-T2 | PASS | `QUALIFICATION_STATUS_MISMATCH` |
| A-T3 | PASS | `QUALIFICATION_FIELD_MISMATCH:execution_source_sha` |
| A-T4 | PASS | structure passes after child SHA refresh; full rejects `EVIDENCE_INDEX_SOURCE_INVENTORY_MISMATCH` |
| A-T5 | PASS | structure passes after child SHA refresh; full rejects `VERIFICATION_REPORT_LEVEL_MISMATCH` |
| A-T6 | PASS | structure => `STRUCTURE_VERIFIED`, `full_evidence_status=NOT_CHECKED` |
| A-T7 | PASS | R3 three-file SHA unchanged |

The original REAL_01 Batch directory is root-owned and not readable by the current user; a direct attempt returned `Permission denied` for `batch_manifest.json`. Full validation therefore used the pre-existing read-only mirror `/tmp/TAG_CH2_C3_3_B_INPUT.6R402O`. The validator recomputed its complete inventory and matched the R3 `source_evidence_root_identity` and `source_file_inventory`; it was not an alternate Context/Batch. This access limitation remains recorded rather than hidden.

R3 SHA unchanged:

```text
l3_qualification.json    ab86b9e378ed4f9fae05346fed4286aed7e8d735757259049c58ef9d9dfce2be
evidence_index.json      7e4b73173bca3eb6cf5f546983b34276f366f50ab72ea8827d9804e688dda4e7
verification_report.json efd8e82d98dc3ff45b8f662d8c43ceb3c0d1fd991d9e01214a73bff83019d60e
```

Candidate six-file SHA also remains exactly the frozen C3 values. No R4 was generated.

## B. Multi-M audit

The detailed result is in `TAG_CH2_C4_0_MULTI_M_AUDIT.md`. C1 schema/export and C2 Context are structurally capable of M≥3, and the Batch plan/coordinator are M²-generic. Current real M=3/4 execution is blocked by the hard-coded historical Problem ID and 4-relation assertions in `c3_c3_full_m2_action.py`, four-edge assumptions in `c3_formal_matrix_model.py`, fixed historical execution-source handling, and four-Attempt L3 checks. `M=3/4 REAL_ROS` remains `NOT_VERIFIED`.

The only timing fact used is four queries in 13.734762969994335 s for the frozen M=2 run. Per-query/fixed overhead evidence is insufficient, so resource prediction is `INSUFFICIENT_TIMING_EVIDENCE` and C4-1 must instrument the M=3 pilot.

## C. Risk and data contract

Static source inspection confirms the production C++ interface `compute_corridor_risk()` and statuses `VALID`, `TRUNCATED`, `EMPTY_CORRIDOR`, `NO_VALID_COST`. It computes occupied/unknown ratios and navigation cost exposure, excludes Costmap value 255, maps occupancy cell centers through world coordinates into independently valid Costmap geometry, records out-of-bounds samples, and requires finite nonnegative weights summing to one within `1e-12`.

The A/B policies, content identities, failure propagation, dataset files, qualification categories and evaluator-only reference matrix boundary are frozen in `TAG_CH2_C4_DATA_CONTRACT_V1.md`. No risk exporter or new risk formula was implemented.

## Evidence and delivery

- Python: 3.10.12; cross-version identity remains `DIFF_DETECTED`.
- ROS/Nav2/Gazebo started: no; Action submissions: 0.
- Original C1/C2/C3 evidence, candidate and certificates modified: no.
- Skill source/active path resolve to the same repository file; SHA-256 `38d4aebeac4ee1e1fcc9053b96c0de72e3f4f7faa9316c76f7a2e38b4952f2d1`.
- `RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`: validator, dedicated test and all contracts/reports are tracked; large source evidence and logs remain external with paths and SHA.

C4-0 completion does not claim M>2 real-query success or an A/B risk dataset. C4-1 and C4-2 require separate authorization.
