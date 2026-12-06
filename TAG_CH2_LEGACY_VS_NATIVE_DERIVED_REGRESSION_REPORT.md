# Legacy vs Native-derived Regression Boundary

Two configurations remain distinct:

- `Legacy Regression Config`: the previously used V2-R1 values, retained for
  algorithm-equivalence tests.
- `Native-derived Comparison Config`: the static Benchmark reference values
  (including K=8, occupancy threshold 65, preemption and escape enabled, and no
  post-goal settle), retained as a comparison candidate only.

The native image source/configuration is `NATIVE_REFERENCE_STATIC_VERIFIED`;
the image did not contain the historical native executable. No claim of full
native runtime equivalence is made. Suppression remains explicitly configured
per experiment and is not silently changed by this refactor.
