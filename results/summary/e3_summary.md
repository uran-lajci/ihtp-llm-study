# E3 and A3: summary

212 versions × 10 seeds on their focus instance; 2103 of 2120 runs feasible.

## Where the best version is

- Final version is the best (lowest median, feasibility first): 12 of 30 sessions.
- Final version significantly worse than the session's best (p < 0.05): 6 of 30.
- Minute of the best version's commit: median 27.3, range 6.7–40.1.
- Earliest version not significantly worse than the best: median minute 15.2.
- Improvement of the median from v01 to the final version: median 1.39 %.
- Gap of the final median to the best result under the rules: median -0.06 %, range -3.33 to 9.41 %.

## Final solvers against the published results

Published results: `baselines/best_under_rules.csv` (best results under the competition rules) and `baselines/upper_bounds.csv` (best known, any method and time), retrieved 21 Oct 2026. E3 ran on a different machine than the competition.

- Median of 10 runs below the best result under the rules: 15 of 30 instances.
- Median of 10 runs below the upper bound: 11 of 30.
- Best of 10 runs below the best result under the rules: 17 of 30.
- Best of 10 runs below the upper bound (new best known solution): 16 of 30: i07 4908 vs 4985 (-1.54 %), i08 6186 vs 6249 (-1.01 %), i09 6572 vs 6611 (-0.59 %), i12 12309 vs 12375 (-0.53 %), i14 9473 vs 9591 (-1.23 %), i15 12384 vs 12486 (-0.82 %), i17 39910 vs 40535 (-1.54 %), i19 42959 vs 43857 (-2.05 %), i21 24243 vs 24526 (-1.15 %), i22 46023 vs 47861 (-3.84 %), i23 37532 vs 37550 (-0.05 %), i25 11114 vs 11517 (-3.5 %), i26 63948 vs 64352 (-0.63 %), i27 50285 vs 50976 (-1.36 %), i29 12052 vs 12199 (-1.21 %), i30 37339 vs 37387 (-0.13 %).

## Committed changes (A3)

182 changes between consecutive versions: 46 improved, 129 no measurable effect, 7 worse (p < 0.05, 10 vs 10 runs, no correction for multiple tests).

| Agent's own assessment | n | measured improved | no effect | worse |
|---|---|---|---|---|
| improved | 118 | 41 | 76 | 1 |
| kept_untested | 41 | 2 | 34 | 5 |
| no_effect | 6 | 0 | 6 | 0 |
| unknown | 17 | 3 | 13 | 1 |

| Change label | n | improved | no effect | worse |
|---|---|---|---|---|
| new_move | 89 | 35 | 49 | 5 |
| move_selection | 89 | 34 | 51 | 4 |
| search_parameters | 57 | 18 | 38 | 1 |
| restart_reheat | 49 | 7 | 38 | 4 |
| threading | 43 | 6 | 34 | 3 |
| other | 28 | 6 | 22 | 0 |
| penalty_weights | 25 | 9 | 16 | 0 |
| robustness | 22 | 4 | 17 | 1 |
| bug_fix | 16 | 7 | 9 | 0 |
| time_management | 13 | 4 | 8 | 1 |
| construction | 8 | 2 | 6 | 0 |
| io | 8 | 3 | 5 | 0 |
| acceptance | 6 | 1 | 5 | 0 |
| objective_model | 6 | 5 | 1 | 0 |
| refactor | 5 | 1 | 4 | 0 |
| remove_move | 1 | 0 | 1 | 0 |
| speed | 1 | 0 | 1 | 0 |
