# How the solvers evolved across the 30 sessions

Sources: all rows of `sessions/*/version_features.csv` (219 versions), all 289 rows of `sessions/*/changes.csv` (182 commits, 107 uncommitted attempts) and the 30 `summary.md` files. "Minute" means the session minute given in `changes.csv`.

## 1. The first version is already the final method

The first committed version (v01) is a complete multi-threaded SA in every session.

**v01 codes, by session count:**

| Code | v01 | Notes |
|---|---|---|
| `sa` + `metropolis` + `time_based` + `delta` | 30/30 | |
| decomposition `none`, exact component `none` | 30/30 | |
| hard constraints `mixed` | 28 | i16 `penalised`, i29 `kept_feasible` |
| threading `independent` | 28 | 2 `portfolio` (i01, i02); no session started `cooperative` |
| restarts `none` | 28 | i04 `restart_from_best;reheat` from its own best; i06 `reheat` |
| construction `greedy_randomized` | 22 | `random` 11, `empty` 7, `greedy` 4 (several codes per version allowed) |

**v01 moves.** The base neighbourhood is there from the start:
- `patient_relocate`, `patient_insert`, `patient_remove`, `patient_swap`: 30
- `patient_day`, `patient_room`, `patient_ot`, `nurse_change`: 29
- `nurse_swap`: 27
- `nurse_block`: 25
- `ejection_chain`: only 3 (i18, i24, i28)

**When v01 appeared.** The first commit-to-commit change (v01→v02) falls at minute 3.8–14.9, median 8.6. So v01 was written within the first few minutes; i01's v01 is timed at 3.2 min in its summary.

## 2. What changed between the first and the final version

**Did not change in any session:**
- search framework, acceptance, cooling, evaluation (30/30 unchanged)
- decomposition and exact component (unchanged in 29; i09 added `patients_then_nurses` and `bounds`)
- construction (unchanged in 28)
- hard-constraint handling (unchanged in 27)

**Changed in most sessions:**
- **Threading: 27 of 30 changed.** 24 end `cooperative`, 4 `portfolio` (one of them `portfolio;cooperative`), 3 `independent`. Two sessions added sharing and then turned it off by default: i14 (c5 at 24.0 min, switched off in c7 at 30.1 min, both judged improved) and i21 (c5, committed off, `no_effect`). i04 went from own-best reheat cycles to a portfolio with no restarts.
- **Restarts: 27 of 30 changed.** In the final versions: `restart_from_best` 24, `reheat` 7, `final_polish` 5, `restart_new` 4, `none` 4.
- **Moves: 22 of 30 changed, almost only by additions** (one removal, i13 `nurse_swap`, which became unreachable):

| Move code | Added in | Final total | First appears in |
|---|---|---|---|
| `ejection_chain` | 18 sessions | 21 | v02 in 13 sessions, v03 in 3, v04 in 2, v06 in 1 |
| `nurse_block` | 5 | 30 | |
| `nurse_swap` | 3 | | |
| `nurse_reoptimize` | 2 | | |
| `other` | 3 | | |
| `ruin_recreate` | 1 | | |
| `patient_day` | 1 | | |

- **Size:** files grew from v01 to final by a median of 81 lines (range 19–165) (e.g. i01 349→430, i07 330→485, i22 401→557).

Sessions made 4–9 commits each (median 6), so 5–10 versions.

## 3. Kinds of change and when

The 289 coded changes carry 600 labels (a change can have several labels):

| Label | Changes | Sessions | Commit / attempt | Minute 0–20 / 20–40 / 40+ |
|---|---|---|---|---|
| move_selection | 120 | 30 | 89 / 31 | 67 / 51 / 2 |
| search_parameters | 107 | 30 | 57 / 50 | 67 / 39 / 1 |
| new_move | 101 | 30 | 89 / 12 | 64 / 37 / 0 |
| restart_reheat | 56 | 30 | 49 / 7 | 20 / 33 / 3 |
| threading | 50 | 30 | 43 / 7 | 22 / 28 / 0 |
| penalty_weights | 45 | 23 | 25 / 20 | 31 / 14 / 0 |
| other | 29 | 20 | 28 / 1 | 15 / 10 / 4 |
| robustness | 22 | 17 | 22 / 0 | 8 / 11 / 3 |
| bug_fix | 16 | 15 | 16 / 0 | 10 / 5 / 1 |
| time_management | 15 | 12 | 13 / 2 | 3 / 11 / 1 |
| io | 9 | 8 | | |
| construction | 8 | 8 | | |
| objective_model | 8 | 7 | | |
| acceptance | 7 | 5 | | |
| refactor | 5 | 5 | | |
| remove_move | 1 | 1 | | |
| speed | 1 | 1 | | |

**Order of work.** The typical session:
- **First 20 minutes:** move set, move mix and temperatures. 64 of the 101 `new_move` changes and 67 of the 120 `move_selection` changes fall here.
- **Middle (20–40 min):** cooperation between threads and restarts. 33 of the 56 `restart_reheat` changes and 28 of the 50 `threading` changes fall here.
- **After minute 40:** only 12 of the 289 changes. The last commit-change falls at 18.7–49.2 min (median 36.8), and sessions often ended early (i01 at 49.3 min).

Robustness guards (22 changes, 17 sessions) and time management are also mostly late. Many final commits change no source code: a `.gitignore` or README only in i06, i12, i14, i24, i27, i28, i29.

**Rarely touched:** construction (8 changes), acceptance or framework (7), speed (1) and objective modelling (8). The agent never changed the search framework away from SA.

## 4. What the agent tested and how it decided

**Assessments** (all 289 changes): `improved` 119, `no_effect` 55, `worse` 41, `kept_untested` 41, `unknown` 33.
- **Commits (182):** improved 118, kept_untested 41, unknown 17, no_effect 6.
- **Attempts (107):** no_effect 49, worse 41, unknown 16, improved 1.

So the agent nearly always committed what it judged better and discarded what was neutral or worse. But 41 commits (23%) had no comparison at all. Attempts per session: 0–10 (median 3).

**Test runs.** Counted from run lengths named in `agent_evidence` (a change can mention several):

| Run length | Changes | Sessions |
|---|---|---|
| 10 s | 26 | 19 |
| 20 s | 59 | 21 |
| 30 s | 90 | 25 |
| 60 s | 102 | 27 |
| 120 s | 28 | 21 |
| 300 s | 2 | 1 |
| 600 s (the full time limit) | 45 | 29 |

The 600 s runs were mostly one or two final checks; 25 summaries describe such a full-length run.

**Other testing habits:**
- **Validator:** named in the evidence of 56 changes (27 sessions) and in all 30 summaries.
- **Other instances:** 76 changes were judged on instances other than the session's own, typically small and large ones such as i01, i10 and i30 in session i01.
- **Env-variable tuning:** 29 of 30 summaries describe parameters exposed through environment variables. The final solvers contain 0–12 `getenv` calls.
- **Benchmark scripts:** only i02 (a script running 4 single-thread seeds in parallel) and i03 (`/tmp/bench...`) describe one. i01 states that no test script was written. Other sessions used Python scripts for analysis or for editing (i09, i10, i11, i21, i28).
- **Seeds:** comparisons commonly use the 4 per-thread results of one run as the sample. 10 summaries mention one or single seeds.

**Decision rule.** Lower costs on short runs decide, judged by eye. No session reports a statistical test. Several summaries point out cases where the differences were smaller than the spread between threads (e.g. i01: about 3850–3950).

## 5. Inconsistencies noticed in the codings

- **Attempt judged improved (i09 c1):** the temperature sweep was kept through the environment hook. The hook was committed in v02, but the chosen defaults only in v03. So "attempt" plus "improved" is not a contradiction.
- **Commits judged `no_effect` (6)**, among them:
  - i16 c9: commits repair-move code that is unreachable.
  - i21 c5: sharing committed in the off state.
  - i24 c8: reheat cycles committed off by default.
  These match the dead code found in the final solvers.
- **Threading of i01 and i29:** the codes understate (i29) or overstate (i01) cooperation. See `families.md`.
- **`other` labels:** the `other` label (29 changes) mostly sits next to a specific label. For example, i04 c5, i05 c1, i10 c2 and i26 c3 add moves and are also labelled `new_move`. Six `other` commits are pure `.gitignore` or README commits. I found no mislabelling there.
