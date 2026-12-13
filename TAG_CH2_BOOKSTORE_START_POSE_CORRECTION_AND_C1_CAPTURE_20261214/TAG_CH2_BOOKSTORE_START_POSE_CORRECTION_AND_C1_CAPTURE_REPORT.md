# TAG_CH2 Bookstore start-pose correction and C1 capture

Task: `TAG_CH2-BOOKSTORE-START-POSE-CORRECTION-AND-C1-CAPTURE-V1`

Status: **COMPLETE** for this contract. The Experiment 3 library remains explicitly `EXPERIMENT3_START_LIBRARY_REVISED_PENDING_FULL_VALIDATION`; no Experiment 3 episode and no C2/C3 query was started.

## Results

- Original `BOOKSTORE_S1=(5.2,5.6,0.11,-pi/2)` is **SUSPENDED_PENDING_VALIDATION**, not confirmed as a unique physical invalidity. Run 96008 is authoritative for the final 0/720 LaserScan and failure; static clearance alone is insufficient.
- Replacement `BOOKSTORE_S1_R1=(-4.956198621824216,5.530404044356381,0.11,-2.653717756491)` passed current identity/readiness and completed one full C1 run.
- Run 96103: `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED → STOP → CLEANUP`; one Start, 11 NavigateToPose submissions, zero ComputePathToPose and zero C2/C3 queries.
- C1: 30 candidate events, 28 strict records, 6 selected Problems; Early/Middle/Late = 2/2/2; selected M = 8, 9, 11, 12, 3, 3; planned M² workload = 428.
- Corridor remains 10 historical qualified Problems / 242 planned relations. Combined cohort is 16 Problems / 670 planned relations, with no new formal reference query submitted.

## Evidence boundary

The large raw evidence remains at `/home/robot/TAG_CH2_BOOKSTORE_START_POSE_CORRECTION_C1_RUN96103`. `source_map_association=NOT_VERIFIED`, C2/C3 qualification is not granted, and the exporter summary records `UNEXPECTED_EXPORTER_EXIT` after 28 successful exports; strict reload and staged selection nevertheless passed and are reported with that caveat. This is not a method-superiority or formal statistical claim.

## Attempts

Run 96101 was a no-Gazebo plan/readiness gate with zero Start. Run 96102 exposed the first actionable failure: the deployed parameter remained `tag_ch2_max_navigate_submissions=10`, so the Explorer could not submit the return goal after frontier exhaustion. It was stopped, cleaned, and not reused. V3 now requires and overrides the parameter to 30. Run 96103 passed the corrected path.

## Delivery self-audit

`RUNTIME_DEPENDENCY_GIT_COVERAGE=PASS` · `ACCEPTANCE_EVIDENCE_INTEGRITY=PASS` · `CORE_READINESS_EVIDENCE_COMPLETE=PASS` · `FULL_DIAGNOSTIC_EVIDENCE_COMPLETE=PARTIAL`. No automatic next Bookstore run, Corridor run, C2/C3 query, or Experiment 3 batch was started.
