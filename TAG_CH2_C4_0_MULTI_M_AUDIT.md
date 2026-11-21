# TAG_CH2 C4-0 Multi-M Source Audit

## Scope and conclusion

This audit is read-only. `M=3/4` is not currently cleared for real execution. The strict C1 schema, C2 Context construction, `expected_edges(M)`, Batch plan/ledger, coordinator loop and matrix primitives are mostly generic; the formal execution wrapper, formal matrix adapter, L3 certificate coverage check and historical source fence contain C3-specific assumptions.

| Classification | File / function | Current behavior and M=2 assumption | C4-1 action and minimum test |
|---|---|---|---|
| ALREADY_GENERIC | `tag_ch2_fixed_problem_exporter.cpp::FixedProblemExporter` | `max_candidates` defaults 12, `planning_horizon` defaults 3; freezes an actual candidate batch. No schema-level M=2 constant. Availability of M≥3 depends on the live frontier batch and horizon. | Keep schema. Add capture fixtures for M=2/3/4 and prove frozen relation count is M². Real M=3 capture remains NOT_VERIFIED. |
| ALREADY_GENERIC | `tag_ch2_fixed_problem_io.cpp::FixedProblemWriter` | Persists candidate count/effective horizon and directed relations from the frozen bundle. | Preserve schema 1 and exact binary64 identity; add M=3/4 round-trip validation. |
| ALREADY_GENERIC | `tag_ch2_frontier_batch_adapter.cpp::adapt_frontier_batch` | Validates source revision, outcome and candidate metadata; no formal M=2 restriction. | Retain source/currency gates; test >2 accepted candidates and suppression metadata. |
| ALREADY_GENERIC | `scripts/c2/reference_context.py::{build,validate}_context` | Context identity derives robot, controlled maps, candidate geometry and planner runtime; candidate list is iterated. | M=3/4 offline context fixtures. Context must bind the selected C1 problem; no schema change. |
| ALREADY_GENERIC | `planner_environment.py`, `controlled_execution_observation.py` | H0, planner instance and recovery operate per query/session rather than relation count. | Scale timeout/resource estimates; preserve H0 and ownership gates for every edge. |
| ALREADY_GENERIC | `batch_attempt_contract.py::create_batch_plan/validate_batch_plan` | Loads strict C1 M, generates ordered M² plan and validates `legal_relation_count == M*M`. | Add M=3/4 contract, ledger replay, interruption and recovery fixtures. |
| ALREADY_GENERIC | `c3_batch_coordinator.py::C3BatchCoordinator` | Serial, one in-flight runner; advances plan `legal_relation_count`; recovery failure stops batch. | Stress 9/16 edges, bounded stop and resume/recovery. No second Action lifecycle. |
| NEEDS_CHANGE | `c3_c3_full_m2_action.py::main` | Hard-codes historical Problem ID, `node_count==3`, `legal_relation_count==4`, four submissions/attempts. | Accept a user-specified strict C1 directory; derive problem ID, M and M² only after loader validation. Bind Context before plan creation. Test M=2 regression plus M=3 dry-run and real controlled run. |
| ALREADY_GENERIC | `c3_real_controlled_runner.py::C3RealControlledQueryRunner` | Executes one relation using existing controlled probe and recovery; no loop-size constant. | Keep single-query interface; coordinator supplies M² relations. Test repeated 9-edge session with one in-flight Action. |
| ALREADY_GENERIC | `c3_execution_proof.py` | Binds plan/request/audit/Context/source identities per Attempt. | Parameterize trusted execution source through deployment evidence, not caller claims; test wrong source/Proof rejection. |
| ALREADY_GENERIC | `c3_full_m2_diagnostic.py::build_full_m2_diagnostic` | Uses plan legal count and observed results. | Add M=3/4 diagnostic completeness fixtures. |
| HISTORICAL_ONLY | G3 single-edge diagnostic paths | Historical four-edge/sample checks describe the frozen C3 experiment. | Do not mechanically generalize; preserve for C3 evidence replay only. |
| NEEDS_CHANGE | `c3_formal_batch_cost.py` | Relation set is generic, but `EXECUTION_SOURCE_SHA` freezes the historical C3 execution commit. | Read source SHA from immutable deployment/source records, require 40-hex, resolve trusted Git object, recompute coordinator/runner object hashes and match Proof/Probe/deployment. Preserve historical C3 behavior. |
| BLOCKING | `c3_formal_matrix_model.py::edge_rows_from_verified` | Explicitly requires 4 verified/committed relations and four finite costs. | Replace 4 with strict-C1-derived M²; verify exact edge set and all finite successful costs. M=2 byte regression plus M=3/4 deterministic matrices. |
| ALREADY_GENERIC | `reference_data.py::{expected_edges,matrix_rows,matrix_identity}` | Computes E_M, (M+1)×(M+1) matrices and M² identity generically. | Keep unchanged; add M=3/4 golden cases including independent reverse edges. |
| NEEDS_CHANGE | `validate_c3_formal_candidate.py` | Derives M from manifest but certificate/provenance tests are based on current 4-edge dataset. | Retain general edge generation; add node count, M², relation index and Attempt coverage fixtures for M=3/4. |
| BLOCKING | `c3_l3_qualification.py` and `validate_c3_l3_qualification.py` | L3 structure validator currently expects exactly 4 Attempts; qualification inherits the C3 formal source path. | Derive M² from strict C1/candidate manifest, compare exact edge/index set, and keep full source revalidation. Test 4/9/16 attempts. |

## C1 capture constraints

- The exporter can request up to `max_candidates=12`; actual M is `min(valid frozen candidates, planning_horizon)` according to the existing freeze/decision bundle. Default horizon 3 permits M=3 if the formal candidate batch contains at least three eligible candidates.
- Candidate source revision, map/candidate temporal fence, suppression metadata and currency must remain valid. Increasing M cannot bypass these gates.
- C1 schema 1 already carries `candidate_count`, effective horizon, ordered candidates and all directed relations. No schema change is required; new fixtures are required.

## C2 and recovery constraints

Controlled Context and H0 are map/planner identities, not M-specific. Runtime grows with the number of edges, while every edge still requires prequalification, one Action terminal, proof publication and H0 restoration. `RECOVERY_REQUIRED` remains a hard stop; no batching or parallel Action optimization is authorized.

## Execution-source trust design

The C4-1 validator shall obtain `algorithm_git_sha` from signed/immutable deployment and source-identity evidence, verify that commit exists in the trusted algorithm repository, hash the coordinator and runner objects from that commit, and match those hashes against Execution Proof, deployment and source records. A CLI-provided SHA alone is never authoritative. Historical C3 remains bound to `b5652490787fffc110811031a4e97b86069ad2e6`.

## Resource estimate

The frozen C3 M=2 diagnostic records four queries and `query_wall_time_s=13.734762969994335`. It does not expose reliable per-edge distributions or fixed setup/recovery breakdown. For planning only, use `T(M)=T_fixed + M²*(T_query + T_restore + T_proof)` and measure each component during the C4-1 M=3 pilot. Current evidence is `INSUFFICIENT_TIMING_EVIDENCE` for a defensible M=3/4 wall-time prediction.

| M | legal relations |
|---:|---:|
| 2 | 4 |
| 3 | 9 |
| 4 | 16 |
| 5 | 25 |

## C4-1 implementation order

1. Add M=2/3/4 offline C1 relation and Batch contract fixtures.
2. Parameterize `c3_c3_full_m2_action.py` using strict C1 and validated Context identities.
3. Replace the historical constant source fence with deployment/Proof/Git-object binding.
4. Generalize formal matrix and L3 coverage counts from strict C1 M.
5. Run historical M=2 byte/identity regressions.
6. Perform one authorized M=3 controlled real run with 9 serial Actions and per-edge H0 recovery.

No M>2 real ROS capability is claimed by this audit.
