# TAG_CH2 C4 Technical Contract V1

## Purpose and boundaries

C4 prepares multiple fixed decision problems and risk features for later controlled experiments. C4 does not alter the unified access cost, risk weights, Action lifecycle or C3 evidence. C4-0 freezes this contract; C4-1 generalizes the trusted M² evidence pipeline; C4-2 exports risk features through the existing C++ implementation; C4-3 assembles qualified cases; C4-4 performs dataset-level validation. D-stage comparison starts only after these gates.

## C4-1: generic directed reference evidence

Input is a schema-1 strict C1 problem. M is the validated candidate count/effective horizon, and legal relations are

`E_M={(0,j)|1<=j<=M} union {(i,j)|1<=i,j<=M,i!=j}`, with `|E_M|=M²`.

Output is a completed immutable Batch, controlled per-edge evidence, deterministic reference matrix and full-source L3 certificate. Required changes are limited to the formal execution wrapper, dynamic execution-source trust binding, formal matrix count assumptions and L3 coverage checks. The coordinator and real runner remain serial with one Action in flight and per-edge H0 restoration.

Acceptance order: M=2/3/4 offline contract tests; historical M=2 byte/identity regression; then one separately authorized M=3 fixed problem and 9 controlled queries. Historical C3 data is never overwritten.

## C4-2: risk feature export

Inputs are a strict C1 problem, an authenticated Context where policy B is requested, and an explicit risk policy. Computation must call the existing C++ `compute_corridor_risk()`; Python may load, invoke, serialize and validate but shall not reimplement risk mathematics.

- `A / ORIGINAL_FROZEN_INPUT`: C1 OccupancyGrid, C1 raw Costmap, C1 frozen relations and C1 risk configuration.
- `B / CONTROLLED_INPUT_VARIANT`: authenticated C2 controlled OccupancyGrid and baseline Costmap, the same C1 relations and the same risk configuration.

Missing or mismatched sources yield `SOURCE_UNAVAILABLE` or `SOURCE_IDENTITY_MISMATCH`; no zero substitution or cross-policy substitution is allowed.

## Risk model

For each directed relation, `g=[occupied_ratio, unknown_ratio, cost_exposure]` and

`R=alpha_occ*occupied_ratio + alpha_unk*unknown_ratio + alpha_cost*cost_exposure`.

Weights come from frozen C1 configuration, are finite/non-negative and sum to one within `1e-12`. R is a bounded score, not a calibrated probability. No channel-width feature is introduced.

## Case and dataset qualification

- `C4_REFERENCE_COMPLETE`: valid L3 certificate, exact M² coverage and finite reference costs.
- `C4_RISK_READY_A/B`: all policy-specific relation features are valid and source-bound.
- `C4_DIAGNOSTIC_ONLY`: retained for failure, coverage or source diagnosis; not an experiment input.

`environment_id`, `episode_id` and `capture_sequence` are mandatory. Multiple captures from one episode and multiple edges within one problem are not statistically independent samples.

Pilot selection uses only pre-query observables: candidate count, spatial distribution, map/unknown coverage, gain distribution and episode. Five to ten pilot problems may cover M=2/3/4; this is not the final thesis sample size. Outcome-aware favorable selection is prohibited.

## D-stage admission boundary

The complete reference matrix is evaluator-only. A strategy never receives unlimited reference costs. The D-stage query budget controller exposes only authorized queried relations. Admission requires `C4_REFERENCE_COMPLETE` and at least one requested `C4_RISK_READY_*` policy with matching content identities and configuration. C4 qualification does not establish strict original/controlled map equivalence, global path optimality, calibrated risk or strategy superiority.
