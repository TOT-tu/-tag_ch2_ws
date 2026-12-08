# Currency Observability A/B Equivalence

The observability path is read-only and serializes existing diagnostics after
the decision/admission result has been computed. It has no callback into
Currency qualification, Planner Admission, DP, fallback, or preemption.

The bounded serialization and deterministic Currency chains compile and pass;
the formal A/B execution comparison is `NOT_RUN` in this P0 because no second
runtime mode was authorized. The required comparison remains decision status,
admission status, Currency reasons, matrix revision, and cleanup result; any
difference is a failure.
