# C3 L3 Qualification Package V1

`l3_qualification_<reference_matrix_id>/` is an immutable, independently generated qualification package. It contains:

- `l3_qualification.json`: qualification status, C1/Context/Batch identity, all six candidate-file SHA-256 values, verifier source SHA and scope.
- `evidence_index.json`: source evidence inventory and four relation/Attempt bindings.
- `verification_report.json`: full-evidence validation states, independent costs, binary64 comparisons and limitations.

The package is generated only after the read-only C1 problem, controlled Context, completed M² Batch, immutable Attempts/Proofs, published edge table and both matrices have been independently checked. The package does not modify or replace the candidate dataset. Publication uses a staging directory and no-overwrite atomic rename; post-publication validation must pass. `REFERENCE_DATA_VALID` is scoped to the specified Controlled Context and recorded evidence; it does not establish strict map-source equivalence, global optimality, risk-model validity or strategy superiority.
