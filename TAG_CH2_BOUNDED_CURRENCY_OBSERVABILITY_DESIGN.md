# Bounded Currency Observability Design

The implementation observes the existing `FullCurrencyObservation` and
`RealRosCurrencyDiagnostic` values at the existing initial-freeze, decision,
pre-submit, and identity-mismatch gates. It does not copy maps, maintain a
second Currency truth, or feed diagnostics back into qualification or DP.

The record is metadata-only because the production Currency decision already
uses the existing receive/content versions, epoch, candidate identity,
endpoints, planner/configuration identity, and geometry. Bounds are explicit:
32 records, 256 KiB maximum record contract, and 2 MiB episode contract. The
ring truncates oldest diagnostics and reports the dropped count. JSON exposes
the bounds and `payload_mode=METADATA_ONLY`; no decision-thread file I/O is
introduced.

Required evidence is the deterministic ROS chain and serialized diagnostics;
map payload capture is not needed when content versions and geometry are
present and valid. Missing-source and indeterminate cases remain visible as
Currency statuses rather than being converted to current.
