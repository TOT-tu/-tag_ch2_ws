# 79021 coverage metric re-evaluation

The existing V2 reference has a fixed primary definition,
`STATIC_INTERIOR_FREE_AREA`, with 59,221 cells (148.0525 m²), and a secondary
robot-center region with 39,522 cells (98.805 m²). Both S0 and S1 now generate
the same static primary region and an explicitly named center region. The
reference remains `BOOKSTORE_REFERENCE_REGION_LIMITED` because non-wall
collision geometry is represented conservatively by 2-D envelopes.

The prior registered evaluation was independently re-run with the archived
artifact loader: it remains diagnostic, not certified, with global P95
0.63749 m and maximum 1.22001 m against a 0.10 m threshold (3,181 samples).
The new
source-boundary classification is:

| source category | samples | residual P95 | residual max | interpretation |
| --- | ---: | ---: | ---: | --- |
| reliable wall structure | 1,858 | 0.31994 m | 1.19428 m | fixed wall evidence still misaligns under the archived transform |
| reliable building boundary | 2,606 | 0.24968 m | 0.27150 m | window/door boundary is not within the certification threshold |
| complex mesh proxy / static envelopes | 18,379 | 0.75148 m | 1.27559 m | unsuitable as strict geometric truth |

These categories are source-defined before looking at residuals. The CSV is
`TAG_CH2_79021_GEOMETRY_RESIDUAL_CLASSIFICATION.csv`; the implementation is
`scripts/e2/analyze_79021_simplified_diagnosis.py`.

Answers to the contract questions:

1. Raw full-map/world consistency is not necessary for a normal rolling
   decision in principle, but it is necessary for a certified world-aligned
   coverage metric.
2. Preserve frame identity, map metadata, timestamp association, TF pair
   provenance, source geometry SHA, registration residual gates, and explicit
   unknown/outside handling.
3. Current coverage is usable with limitations for diagnosis only; it is not a
   formal qualification gate.
4. The archived evidence does not justify claiming that the current metric is
   world-aligned or that a new reference would pass.
5. No new real exploration was performed and no historical decision was
   rewritten.
6. The Chapter 2 algorithm definition need not change.
7. The next minimal step is an independently validated, source-aware
   registration/coverage gate; no SLAM, Nav2, Currency, or algorithm change is
   authorized by this diagnosis.

Conclusion: `COVERAGE_EVALUATION_USABLE_WITH_LIMITATIONS`.
