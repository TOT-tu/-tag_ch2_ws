# TAG_CH2 cross-repository A/B regression comparison

Task: `TAG_CH2-E2-NAV-PREEMPTION-CROSS-REPO-REGRESSION-RECOVERY`

## Controlled identities

Both groups used the same Algorithm source (`a1799065e7bf1b9dc1ddbe332ff2657afbf0c706`), the same Jazzy container image, Debug/`BUILD_TESTING=ON`, the same test binaries and inputs, and isolated build/install trees.

| Group | Explorer source | Embedded revision | Expected revision | ROS domain | Result |
|---|---|---|---|---:|---|
| A | `c6ddb1b594bf92793f451ccc876302fcaf796623` | `c6ddb1b594bf92793f451ccc876302fcaf796623` | same | 231 | both PASS |
| B | `afb52e1cac7e3374589ba6c2ae09d2201c6feade` | `afb52e1cac7e3374589ba6c2ae09d2201c6feade` | same | 230 | both PASS |

The embedded values were verified from the built Explorer shared libraries (`strings`), from CMake cache overrides, and at runtime from the Explorer candidate-export log. The actual test-linked library was verified after sourcing the group-specific install overlay with `ldd`; it resolved to the group-specific `install/frontier_exploration_ros2/lib/libfrontier_exploration_ros2_node.so`.

## Failure reconstruction

The earlier failing run started A and B concurrently on the default ROS domain. Both tests use the same node names, topics, session, batch and decision identities. The first rejected request in each process was a foreign request from the other group:

| Group receiving request | Required/embedded identity | Foreign request identity | Actual gate predicates |
|---|---|---|---|
| A | `c6ddb1...` | `afb52e1...` | R8 and R9 true; R1–R7/R10 false for the first rejection |
| B | `afb52e1...` | `c6ddb1...` | R8 and R9 true; R1–R7/R10 false for the first rejection |

The request object identity was the deterministic fixture identity: `session_id=deterministic-currency-chain`, `batch_id=42`, `decision_id=100`. The resulting generic `REQUEST_IDENTITY_OR_SINGLE_INFLIGHT_GATE` and stale-result warnings were therefore expected safety behavior under cross-domain contamination, not evidence of a production single-inflight defect.

The previous standalone build had a separate identity defect: Explorer was built with an empty `FRONTIER_EXPLORATION_SOURCE_REVISION_OVERRIDE` and logged `source_revision=UNKNOWN`, while the test expected the old `c6ddb1...` revision. The corrected A/B builds set both Explorer and Algorithm expected revisions explicitly.

## Results

With valid isolated domains, both groups passed independently:

- `test_tag_ch2_deterministic_ros_chain`: A PASS, B PASS.
- `test_tag_ch2_two_consecutive_currency_recovery`: A PASS, B PASS.
- The same B-group build passed the three identity/safety regressions (`test_tag_ch2_online_admission`, `test_tag_ch2_decision_ros_bridge`, `test_tag_ch2_real_refreeze`) and the four Explorer regressions (`test_unified_navigation_dispatch`, `test_preemption_flow`, `test_control_service_and_idle`, `test_candidate_export`).

The negative identity coverage remains active: bridge identity mismatch, online admission identity/currency rejection, invalid formal batch/refreeze rejection, and delayed-query single-inflight assertions all passed. No production source, Currency logic, or Preemption logic was changed in this recovery task.

## Root-cause decision

`FIRST_REJECTION_ROOT_CAUSE: CONFIRMED_TEST_ENVIRONMENT_CROSS_DOMAIN_CONTAMINATION`

`BUILD_IDENTITY: VERIFIED_AFTER_CORRECTION`

`CONTROLLED_AB_COMPARISON: COMPLETED`

The A/B result is A PASS/B PASS, so the previous P0 preemption modification is not implicated in the cross-repository regression. The correct recovery is an isolated, identity-consistent test procedure; no production fix is authorized or needed.
