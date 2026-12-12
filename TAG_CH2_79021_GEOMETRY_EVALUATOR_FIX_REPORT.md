# TAG_CH2-CH2-COVERAGE-EVALUATOR-FIX-AND-THREE-BASELINE-INTEGRATION

## Geometry evaluator status

`GEOMETRY_EVALUATOR_FIXED`

The old evaluator remains preserved. The corrected evaluator now uses
`A \ erode(A)` for raster boundaries, validates the OccupancyGrid origin
quaternion, applies origin yaw when converting occupied cells to world
coordinates, and partitions every sampled cell exactly once into Known Free,
Known Occupied, Unknown, or Outside Map.

Unknown is no longer counted as Known Free. The threshold remains the existing
offline threshold: values `0..49` are Known Free, values `>=50` are Known
Occupied, and `-1` is Unknown.

## 79021 result

The archived compressed map is decompressed before hashing. The raw signed-int8
row-major data SHA is
`a14d50022817bade3ff0c84b9b3693082007a11564a7bda69c05a9b6a5e2d9bf`.
The `.int8.gz` artifact has a separate compressed SHA in the machine-readable
TF report. Neither historical raw evidence nor the original evaluation file
was overwritten.

The corrected boundary classification gives:

| category | boundary samples | Known Free | Known Occupied | Unknown | Outside | P50 | P95 | max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| reliable wall structure | 1,647 | 17 | 155 | 1,442 | 33 | 0.13047 m | 0.32273 m | 1.19428 m |
| reliable building boundary | 792 | 53 | 343 | 386 | 10 | 0.04210 m | 0.25754 m | 0.27150 m |
| complex mesh proxy | 3,017 | 2,175 | 267 | 575 | 0 | 0.14449 m | 0.69321 m | 1.22001 m |

These are `NEAREST_OCCUPIED_DIAGNOSTIC` values. They are not
`VALIDATED_STRUCTURE_CORRESPONDENCE`: a nearest occupied cell may belong to a
different object. Unknown and outside samples are reported as missing
observations, not converted into geometric error.

The historical result remains exactly `GLOBAL_P95=0.6374857476848712 m`,
threshold `0.10 m`, status `NOT_VERIFIED`. The production evaluator was rerun
and reproduced that result. The corrected structural evidence still fails the
0.10 m gate, so the formal conclusion is:

`COVERAGE_EVALUATION_NOT_QUALIFIED`

There is no credible evidence here of severe SLAM deformation. The evidence
supports a frame/registration and reference-geometry qualification failure;
the nearest-neighbor diagnostic cannot distinguish proxy mismatch,
discretization, map-coordinate error, and environmental representation error.

## Coverage scope

The 148.0525 m² primary region remains the fixed static interior free area; it
is not the entire physical world or a claim of physical explorability. The
98.805 m² S0/S1 robot-center region remains auxiliary. Six snapshots were
recomputed with `exploration_end` as the preferred exploration-stage snapshot;
`return_succeeded` and `cleanup_final` are auxiliary only. All corrected
coverage values are `DIAGNOSTIC_ONLY` and formal coverage remains `NOT_VERIFIED`.

## Delivery integrity

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

The evaluator, corrected tests, Original integration, three-baseline
preflight harness, reports, and small JSON/CSV artifacts are in this commit.
The immutable 79021 archive and raw ROS evidence remain outside Git and are
bound by SHA in the reports. External dependencies are the frozen benchmark
world, Explorer checkout, and existing Jazzy/container environment; no new
ROS build or real runtime was required.

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

All claims below are supported by current-source tests or explicitly marked
static/offline; no synthetic result is presented as real ROS evidence.
