# 75001 final frontier / navigation audit — acceptance matrix

Status: COMPLETE (offline audit delivered with explicit evidence gaps). This is not a claim that missing historical Candidate/map content was recovered.

| Requirement | Frozen production entry / evidence | Required observation | Status |
|---|---|---|---|
| A1/A2 | Decision17 trace/audit; frozen bridge horizon and candidate/node index code | N=1 inferred from min(8,N)=1; DP1↔source0↔sequence0; Request/Freeze33 vs Dispatch34 retained; exact coordinates/G/frozen pose NOT_VERIFIED | AUDITED_WITH_DATA_GAPS |
| A3 | benchmark.log:646, frontier_explorer.log:145–150; UUID feedback; odom | Euclidean≈11.219m, odom≈11.837m, wall≈27.530s; planned path and exact cancel straight distance NOT_VERIFIED | AUDITED_WITH_DATA_GAPS |
| B1–B5 | 17 per-decision traces/audits; runtime cost/candidate/competition code | No cross-decision full Candidate record; FRONTIER_IDENTITY_NOT_VERIFIED; no claimed avoidable savings; cost model already gain-weighted | AUDITED_WITH_DATA_GAPS |
| C1–C4 | Frozen dispatch/maps/node code; 11 distinct UUIDs independently joined to Action Status | Eight threshold cancels satisfy ≤0.5; all nine cancel ACKs and CANCELED statuses; later Nav2 starts after preceding terminal logs; MAP_REVEAL_NOT_VERIFIED | VERIFIED_LIFECYCLE; MAP_NOT_VERIFIED |
| C5/C6 | global cost97 log vs readback threshold65; benchmark.log:441–445; D4→D5 | Goal10 blocked cancel distinct from return11; exact pre-block grid history missing; ABORTED at BT goal-ack stage followed by fresh Decision | VERIFIED_DIRECT_EVENTS; DEEP_CAUSE_NOT_VERIFIED |
| D/E/Q1–Q10 | Both reports, history/goal CSV, result JSON | NO_ORDERING_CHANGE_JUSTIFIED; one minimal evidence next task; three indicator levels; no coverage substitution | ANSWERED_WITH_EVIDENCE_LIMITS |
| Evidence / delivery | Original archive, unchanged extraction, source Git objects, versioned script/tests | Hash verified; parser checks 5/5; raw regular files unchanged; only scoped reports/analysis code committed | PASS |

Algorithm delivery base d545823eef45feee60b119beff0d57e84cf9b2a5; runtime eef5fb82be31e2970b41e5d54d00cec9ae3e2388.
Explorer runtime/HEAD 710f176b0d9be26884a2e92ab73b613b6922eb30.
Archive SHA-256 verified: 097af1231fedbb346d21a782799086b923a67bfc7565a95aabdaee5b66062d80.

## Actual commands / assertions / scope

```text
python3 scripts/e2/audit_75001_frontier_navigation.py \
  --root /home/robot/TAG_CH2_E2_LIGHTWEIGHT_BOOKSTORE_75001_EVIDENCE/attempt_01 \
  --archive /home/robot/TAG_CH2_E2_LIGHTWEIGHT_BOOKSTORE_75001_EVIDENCE.tar.gz \
  --output-dir /home/robot/tag_ch2_ws
python3 scripts/e2/test_audit_75001_frontier_navigation.py
diff -qr --exclude='*.sock' <original attempt_01> <previously hash-verified Release extraction/attempt_01>
```

All returned exit 0 on final verification. Actual parser tests: min-horizon equality does not invent N; CANCELED is never renamed SUCCEEDED; odometry arc integration differs from chord; original evidence cannot be output destination; actual 11 Goal UUID/terminal joins, 8 distance+1 blocked+1 aborted+1 return-success categories, N=1 and explicit unknown history/coverage. Five tests ran, no skips; `TAG_CH2_75001_AUDIT_TEST.log` is ORIGINAL_LOG. These test the offline analysis, not a new ROS behavior or a production algorithm change.

The analyzer reads frozen production files using `git show` and records their content SHA-256. The source check only establishes interpretation identity; observed traces, source-derived horizon relationship, log lines, Action Status and odometry provide the actual behavioral evidence. Full original regular-file digests and all 17 trace inputs are indexed in the result JSON. Goal roles additionally bind the actual RETURN_SUCCEEDED dispatch/UUID event; they are not guessed from goal order alone.

Data gaps are audit conclusions allowed by the contract. There is no PASS claim for reconstructed candidate coordinates/size, historical frontier identity, map reveal, exact planned path or environment coverage. No new simulation, code build, Currency qualification rerun or G0–G8 run was performed.

## Delivery checks

RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS — the only new executable analysis dependencies are `scripts/e2/audit_75001_frontier_navigation.py` and its test. No unversioned external helper is needed. External inputs are the documented unchanged 75001 Release/archive and the two frozen Git commits. Reproduction can use the local original evidence or a hash-verified extraction; the evidence-dependent unittest requires the documented local evidence path (otherwise it explicitly skips, and such a run is not a full audit test PASS).

ACCEPTANCE_EVIDENCE_INTEGRITY: PASS — completion here means all requested audit questions were investigated and answered at supported confidence, not that unrecorded fields became verified. Missing content and partial reconstruction are explicitly retained in both reports, CSV blank fields and JSON null/false values.

The effective tag-ch2-delivery skill was read in this conversation; active `/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md` resolves to the tracked `.agents/skills/tag-ch2-delivery/SKILL.md`. SHA-256 `1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2` matched. No skill changes. Independent automatic runtime skill activation remains UNVERIFIED; the instructions were directly read and applied.

Explorer production files/HEAD remain unchanged. Algorithm production files remain unchanged; only this audit's reports, CSV/JSON, test log and analysis scripts are delivered. The five pre-existing unrelated untracked files remain unmodified/uncommitted. Final delivery SHA and verified remote HEAD are reported in the handoff to avoid self-referential document hashes.
