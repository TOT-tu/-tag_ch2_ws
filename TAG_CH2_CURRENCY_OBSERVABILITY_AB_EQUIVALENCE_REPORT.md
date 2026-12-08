# Currency Observability A/B Equivalence

The observability path is read-only and serializes existing diagnostics after
the decision/admission result has been computed. It has no callback into
Currency qualification, Planner Admission, DP, fallback, or preemption.

The production deterministic ROS chain was executed twice. A enabled bounded
Currency serialization; B set `currency_observability_enabled=false`, which
suppressed only diagnostic serialization. Both exits were 0 and both produced
the same recovery/dispatch result. Canonical comparison over decision status,
admission/recovery result, matrix revision, query trace, navigation dispatch,
and Oracle cleanup was equal. A had non-empty Currency records; B had zero
serialized records as intended. Evidence: `/tmp/tag_ch2_p0_ab_a2` and
`/tmp/tag_ch2_p0_ab_b2`.
