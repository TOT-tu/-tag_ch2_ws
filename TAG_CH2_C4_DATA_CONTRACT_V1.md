# TAG_CH2 C4 Data Contract V1

## Identity rules

All IDs are lowercase SHA-256 of explicitly versioned canonical semantic payloads; filesystem paths, timestamps, PID and random UUID are provenance only. File SHA-256 is byte identity and is distinct from semantic dataset identity. Floating-point values use finite binary64 and deterministic 17-digit serialization.

Every risk row binds `problem_id`, `reference_context_id`, `reference_matrix_id`, `risk_input_policy`, `occupancy_content_id`, `costmap_content_id`, `risk_configuration_id` and `risk_implementation_sha`.

## `dataset_manifest.json`

Required fields: `schema_version:int=1`, `dataset_id:sha256`, `selection_protocol_id:sha256`, `case_count_total:int>=0`, `case_count_reference_complete:int>=0`, `case_count_risk_ready_A:int>=0`, `case_count_risk_ready_B:int>=0`, `case_registry_sha256:sha256`, `data_contract_version:string=C4_V1`. Counts are recomputed from the registry.

## `case_registry.csv`

Columns and types:

`case_id:sha256`, `environment_id:string`, `episode_id:string`, `capture_sequence:int>=0`, `problem_id:sha256`, `reference_context_id:sha256-or-empty`, `reference_matrix_id:sha256-or-empty`, `candidate_count:int>=1`, `legal_relation_count:int=M²`, `planning_horizon:int>=1`, `reference_qualification:enum`, `risk_A_status:enum`, `risk_B_status:enum`, `dataset_eligibility:enum`, `exclusion_reason:string-or-empty`.

Every attempted problem is recorded, including excluded cases.

## `risk_features_A.csv` and `risk_features_B.csv`

One row per legal directed relation, canonical edge order. Required columns:

| Field | Type/unit | Rule |
|---|---|---|
| schema_version | int | 1 |
| problem/context/matrix IDs | sha256 | source binding |
| risk_input_policy | enum | `ORIGINAL_FROZEN_INPUT` or `CONTROLLED_INPUT_VARIANT` |
| source_node_id,target_node_id | int | member of E_M |
| relation_identity | sha256 | strict C1 relation identity |
| occupancy_content_id,costmap_content_id | sha256 | exact content and geometry identity |
| risk_configuration_id | sha256 | frozen parameters and weights |
| risk_implementation_sha | 40-hex Git SHA | C++ implementation source |
| corridor_half_width_m | finite double, m | >0, frozen C1 value |
| occupied_threshold | int | [0,100] |
| corridor_cell_count | int | >=0 |
| occupied_cell_count,unknown_cell_count | int-or-empty | empty when feature unavailable |
| occupied_ratio,unknown_ratio | finite double [0,1] or empty | no synthetic zero |
| valid_cost_sample_count | int | >=0 |
| cost_sample_coverage | finite double [0,1] or empty | valid samples/corridor cells |
| cost_exposure | finite double [0,1] or empty | cost 255 excluded; denominator 254 |
| risk_score | finite double [0,1] or empty | present only for VALID |
| feature_status | enum | `VALID`, `TRUNCATED`, `EMPTY_CORRIDOR`, `NO_VALID_COST`, `SOURCE_UNAVAILABLE`, `SOURCE_IDENTITY_MISMATCH` |
| failure_reason | string-or-empty | nonempty for invalid status |

Occupancy values must satisfy the validated grid contract; unknown cells remain distinct. Costmap cells are sampled at occupancy-cell world centers, allowing different valid geometries. Out-of-bounds samples reduce coverage; value 255 is unknown and excluded. Zero valid cost samples produce `NO_VALID_COST`.

## `experiment_input.json`

Required fields: `problem_id`, `reference_context_id`, `reference_matrix_id`, `risk_input_policy`, `candidate_count`, `planning_horizon`, `candidate_information_gains`, `heuristic_matrix_binding`, `reference_matrix_binding`, `risk_features_binding`, `risk_configuration_id`, `reference_qualification`, `risk_input_qualification`.

`reference_matrix_binding` is evaluator-only. The policy-side view is produced by the D-stage budget controller and contains only admitted queried edges. Direct unrestricted matrix reads by a strategy are contract violations.

## Source policies

Policy A uses the frozen C1 occupancy and raw Costmap. Policy B uses the authenticated C2 controlled occupancy and baseline Costmap; content and geometry are verified even if restored from C1. Policies are separately qualified and never substitute for each other.

## Publication and validation

Manifests, registries and feature files are staged, fsynced and published without overwrite. Validators check exact file/column sets, canonical order, M² completeness, finite values, identities and source qualification. Any missing feature remains empty with an explicit status; it is never converted to a valid zero-risk row.
