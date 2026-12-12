# Bookstore three-baseline formal configuration V2

| field | Original MRTSP | Heuristic DP | Ours |
| --- | --- | --- | --- |
| scene | Bookstore | Bookstore | Bookstore |
| start | S0 | S0 | S0 |
| candidates / horizon | 12 / 8 | 12 / 8 | 12 / 8 |
| planner refinement budget | N/A | 0 | 3 |
| DP budget | Original MRTSP DP | 32 | 32 |
| Lightweight | N/A | off | on |
| Endgame | N/A | off | off |
| map quality | same fixed indoor ROI | same fixed indoor ROI | same fixed indoor ROI |

The table is only a summary. Admission is computed by the production YAML
parser and `validate_ch2_formal_bookstore.py`; it is not accepted from this
table alone. Original remains a separate MRTSP target-selection mechanism and
does not start `/tag_ch2_online_decision_node`.

Seed is recorded separately from seed application. Current result:
`seed_recorded=79021`, `seed_applied_to_simulator=NOT_VERIFIED`.
