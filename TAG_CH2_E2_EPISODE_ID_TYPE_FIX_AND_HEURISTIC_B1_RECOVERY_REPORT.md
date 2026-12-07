# TAG_CH2-E2 Episode ID Type Fix and Heuristic B1 Recovery Report

## 1. Final status

**INCOMPLETE / CLEANUP_UNCONFIRMED**

The production Episode ID type defect was fixed and verified. A real Heuristic Bookstore Pilot reached the production Explorer Start and executed online decisions and NavigateToPose goals, but it did not reach natural frontier exhaustion or return-to-start. The run was stopped after `EXPLORATION_RECOVERY_EXHAUSTED`; the container and host-side ROS processes were cleared, but the E1 internal `process_cleanup_summary.txt` was not produced, so cleanup is not claimed as fully confirmed.

No Ours Pilot and no formal paper episode were run.

## 2. Scope and source identity

- Algorithm source used for runtime: `b23e2bb377f5574ac4cc849f8bb7830254e36744`.
- Explorer source/fix: `3f598f89939748bc0351e417650d4c86bccd659b`.
- Explorer fix commit was pushed to `origin/tag-ch2-dev`.
- Algorithm source was not modified by this task; the existing untracked E1 reports and historical debug logs were preserved.
- Runtime image: `autonomous-exploration-benchmark:jazzy-harmonic`.
- Runtime image ID: `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`.
- Configured RMW: `rmw_fastrtps_cpp`; runtime preflight reported actual RMW as `rmw_fastrtps_cpp`.
- Deployment manifest SHA-256: `585a5b07a3b1fa33ed5333d74894b41523ed2fc2559ea8edf2c6bcda44ecc74f`.
- Manifest: `/home/robot/TAG_CH2_E2_EPISODE_ID_TYPE_FIX_AND_HEURISTIC_B1_RECOVERY_EVIDENCE_V2/manifest/tag_ch2_e2_heuristic_b1_recovery_manifest.json`.

Critical deployed artifact hashes are recorded in `.../critical_artifacts.sha256`; the installed Launch hash is included there and its installed source contains the explicit `ParameterValue(..., value_type=str)` wrapper.

## 3. Minimal fix

`frontier_exploration_ros2/launch/frontier_explorer.launch.py` now wraps the Episode ID LaunchConfiguration as:

```python
episode_boundary_episode_id = ParameterValue(
    LaunchConfiguration("episode_boundary_episode_id"),
    value_type=str,
)
```

No Explorer C++ code, Algorithm code, Nav2, SLAM, or Gazebo code was changed. The fix preserves the Episode ID contents and only constrains the Launch-to-ROS parameter type.

## 4. No-Gazebo verification

The new production-Launch subprocess test was added at `frontier_exploration_ros2/test/test_frontier_explorer_launch_parameter_types.py` and registered through `ament_cmake_pytest`. It launches the installed production Launch, uses `autostart=false`, reads parameters through ROS parameter services, and shuts down the isolated Explorer process.

The following six IDs were each verified as exact ROS strings, including leading zeroes and values that could otherwise be parsed as boolean or float:

`20261207203854`, `E2-HEURISTIC-001`, `000123`, `true`, `false`, `123.45`.

`use_sim_time`, `autostart`, and `episode_boundary_observation_enabled` remained boolean. Focused Explorer CTest result: **11/11 PASS**, including the new test in 38.14 seconds. No Gazebo, Start, Nav2 Action, or formal episode was used by this test.

## 5. Build, regression, and deployment

The three-package Debug overlay built successfully from the frozen Algorithm source and the fixed Explorer source. Focused results:

- Algorithm package: **16/16 PASS**.
- Explorer package: **11/11 PASS**.
- ROS adapter package: **22/25 PASS**; three failures were retained as failures: the historical deterministic ROS-chain timing failure and two C4 tests requiring unavailable historical external fixture paths. No source was changed to mask them.
- Deployment manifest validation: **PASS**.
- Installed Launch fix inspection: **PASS**.
- Capture → E2 → E1 no-Gazebo preflight after adding the required read-only Explorer Git checkout: **PASS** (`20261207211156`).

The first preflight (`20261207211132`) failed before ROS because the Explorer Git checkout was not mounted; it produced no Bookstore or Start and was retained as a diagnostic attempt.

## 6. Real Bookstore attempts

### Attempt A: preflight source-mount correction

- Run ID: `20261207211132`.
- Result: preflight failed before ROS (`source checkout missing .git`).
- Bookstore start: 0.
- Explorer Start: 0.
- Action submissions: 0.
- Root cause: runtime source checkout mount omitted.
- Fix: added the read-only Explorer Git checkout; the fresh preflight `20261207211156` passed.

### Attempt B: capture evidence-root collision

- Run ID: `20261207211306`.
- Result: E2 capture exited before ROS because the reservation file had been placed inside the evidence root that `capture_e2_runner.py` requires to be newly created.
- Bookstore start: 0.
- Explorer Start: 0.
- Action submissions: 0.
- Fix: used a fresh Run ID and placed identity reservation outside the capture evidence root.

### Attempt C: real Heuristic Bookstore Pilot

- Run ID / Episode ID / boundary Episode ID: `20261207211423`.
- ROS domain: `222`.
- Algorithm: `HEURISTIC_DP_ONLINE`.
- Scene: `bookstore`.
- Bookstore starts: 1.
- Explorer Starts: 1, accepted response recorded in `episode/explorer_start.log`.
- Persistent Nav2 gate: **PASS**; stable readiness: **PASS**.
- Runtime parameter readback: Heuristic strategy, legacy path `false`, baseline fallback `true`, `Bq=0`, `M=12`, `K=8`, `Bdp=32`, `phase1_alpha=0.4`, `autostart=false`, return-to-start `true`.
- Formal decisions: 6.
- NavigateToPose submissions: 3; all observed terminal status `5` (canceled).
- Extra ComputePathToPose submissions: 0.
- Baseline fallback decision count: 0 in the recorded closure summary, although the selected navigation reason was `QUERY_BUDGET_EXHAUSTED`.
- Natural frontier exhaustion: not reached.
- Return-to-start goal: not dispatched.
- Stop: not independently confirmed by the E1 application evidence.
- Failure: repeated currency invalidation / refresh failures followed by `EXPLORATION_RECOVERY_EXHAUSTED`.

The production Explorer log confirms that the pure numeric Episode ID was accepted and published in the episode boundary event. This directly resolves the previous integer-vs-string startup failure.

The run evidence is under:

`/home/robot/TAG_CH2_E2_EPISODE_ID_TYPE_FIX_AND_HEURISTIC_B1_RECOVERY_EVIDENCE_V2/runs/20261207211423/`

The container was stopped only after the last action terminal states were trusted and `ORACLE_IDLE_CONFIRMED` was recorded. Host residual checks then found no `gzserver`, `gzclient`, Gazebo, Explorer, Algorithm, or metrics process; the exact runtime container was inspected and removed. However, because the container stop ended the runner before E1 emitted `process_cleanup_summary.txt`, the task-level cleanup status remains unconfirmed.

## 7. Heuristic observations

- Preemption: no untrusted action terminal was observed.
- Blocked goal: no distinct blocked-goal diagnostic was recorded.
- Escape: no Escape candidate was recorded.
- The observed failure was currency invalidation and bounded recovery exhaustion, not the repaired Episode ID type mismatch.
- The run did not provide evidence for natural completion, return success, or a reusable successful runtime reference.

## 8. Acceptance matrix

| ID | Requirement | Status | Evidence / reason |
|---|---|---|---|
| T1 | Explicit Episode ID string fix | PASS | Explorer commit `3f598f8`; installed Launch verified |
| T2 | No-Gazebo Launch parameter contract | PASS | Six IDs plus boolean parameters; 11/11 Explorer CTest |
| T3 | Isolated production Launch and readback | PASS | Production Launch subprocess test; process survived and cleaned in test |
| T4 | Build and affected regression | PARTIAL | Build succeeded; Explorer and Algorithm focused suites pass; adapter 3 historical/environment failures retained |
| T5 | Manifest and installed Launch | PASS | `MANIFEST_VALID`; manifest SHA recorded above |
| T6 | Capture → E2 → E1 preflight | PASS | Fresh preflight `20261207211156` |
| T7 | Real G0–G5 gates | PASS | G0–G2 identity/display/deployment, G3 Bookstore, G4 persistent stable readiness, G5 runtime identities/readback |
| T8 | Trusted Explorer Start | PASS | One accepted Start response |
| T9 | Heuristic online decision/navigation | PARTIAL | Six online decisions and three NavigateToPose submissions; recovery exhausted |
| T10 | Natural completion and return | FAIL | No natural exhaustion; no return goal |
| T11 | Stop/action/oracle/environment cleanup | INCOMPLETE | Action terminals and Oracle idle trusted; E1 cleanup summary absent |
| T12 | Attempt evidence and budget accounting | PASS | All three attempts listed with fresh IDs and retained evidence |
| T13 | Successful runtime reference | NOT_APPLICABLE | No complete successful Pilot |

## 9. Ours readiness

The corrected Launch and deployment path establish a stronger pre-Gazebo and pre-Start basis for a future Ours engineering Pilot. They do **not** establish successful exploration completion, return-to-start behavior, or fully confirmed application cleanup. Ours must perform its own configuration, identity, persistent-readiness, action, completion, and cleanup checks.

## 10. Delivery boundary

This report and its JSON result are the only Algorithm-repository deliverables for this task. No successful runtime reference document is created because the success precondition was not met. Docker images, build/install/log directories, and Xauthority material are not committed.

## 11. Delivery self-audit

- `RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS` for the project-owned production entrypoints and the Episode ID test: the Launch file, test, CMake registration, package dependency, and E1/E2 scripts are Git-tracked; the runtime image, ROS installation, build overlay, and raw ROS logs remain explicitly external artifacts with identities recorded above.
- `ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL` for full-task acceptance because T10 and T11 are not satisfied. The report deliberately retains `FAIL`, `PARTIAL`, and `INCOMPLETE` states instead of promoting them to PASS.
- `SKILL_SOURCE_PATH: /home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`.
- `SKILL_SOURCE_SHA256: 1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`.
- `SKILL_ACTIVE_PATH: /home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`.
- `SKILL_ACTIVE_SHA256: 1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`.
- `SKILL_POLICY_MARKER_FOUND: PASS`; `SKILL_CONTENT_MATCH: PASS`; `SKILL_RUNTIME_ACTIVATION: VERIFIED_BY_READ`.
