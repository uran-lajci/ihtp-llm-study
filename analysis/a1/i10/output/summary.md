# Session i10: how the solver was developed

**(a) First version (v01, 6.6 min, 225 lines).** A single-file simulated annealing over the full solution: admission day, room and theatre for each patient, plus one nurse for every room-shift. There is no real construction. The search starts with no patient scheduled (occupants fixed in their rooms) and a random working nurse on every room-shift. Unscheduled mandatory patients carry a large penalty, so the SA has to insert them. Moves, chosen from fixed shares:
- 45% one-patient moves: insert at a random day/room/theatre; remove an optional patient; new day, room or theatre; ±1 day; or all three at once.
- 10% swap of two patients (rooms only, or whole assignments).
- 20% single nurse change.
- 13% nurse block of 1–7 days on the same shift type.
- 12% nurse swap of two rooms over 1–4 shifts.

Admission windows and room compatibility are never broken. Capacity, gender mix, uncovered rooms and theatre/surgeon overtime are penalised (×1000). Evaluation is fully incremental (delta), and a `fullCheck` rebuild confirms the cost at the end. Acceptance is Metropolis. The temperature falls geometrically with elapsed time, from 200 to 0.5. Four independent threads run, the best feasible solution is written, and the run stops at the limit minus max(1 s, 2%). The first 20 s run on i10 gave 21415, and the validator gave the same cost.

**(b) Evolution.**
- **v02 (10.4 min):** adds a "replace" move (an unscheduled patient takes a scheduled one's slot). Nurse moves are biased toward occupied room-days, and the block move gets an any-shift-type variant. T0/T1 and a NONURSE diagnostic become environment variables. 20 s results did not clearly beat v01. The agent made no comparison.
- **v03 (14.6 min):** lower hard weights: 500 for capacity/gender/uncovered, 10 per overtime minute. These were picked from four 30 s settings (10/500 gave 21150–21330). A two-phase option (no nurse costs first) was tested and left off.
- **v04 (22.6 min):** biased day/theatre/room picks (spare surgeon time, theatres already open, free beds), and the nurse block can skip non-working days. A new round scheme: after 60% of the time, all threads restart twice from the global best with T0=30 (cooperative threading).
- **v05 (35.5 min):** only the default changes, NR 2→0, which returns to independent single anneals. The reason: in a 600 s run of v04 the restart rounds never improved on the round-0 best (20760). The only check of v05 was one 600 s run (seed 7), which gave 20675 and was feasible.
- **Not committed:** T0 = 100/400 (7.6 min) and 600/60 (23.6 min) via environment variables, and a continuity-biased nurse-change move (24.3–35.3 min). That move was worse in one 30 s comparison and was removed with `git checkout`.

**(c) Working pattern.** The agent spent about 6 minutes on analysis: instance statistics, the validator's cost functions and output format, and weights across i01/i10/i20/i30. It then wrote the whole solver in one go. After v01 it used small Python scripts to analyse solutions. It found that surgeon capacity limits scheduling (16680 minutes requested vs 11040 available) and that unscheduled optional patients dominate the cost.

Nearly all tests were on i10 with all 4 threads:
- 20 s runs first, then 30 s runs, usually with seed 3. The agent compared the four per-thread bests of one run.
- Parameters were exposed as environment variables (T0, T1, PH1, T0B, HWM, HWC, R1, NR, T0R), so variants ran without code edits.
- Generalisation was checked once: 15 s runs on i01/i05/i18/i25/i30, all feasible (14.5 min).
- Two 600 s runs ran in the background (v04 at 23.9 min, v05 at 35.5 min). The agent polled them with `sleep`.

Keep/drop decisions rested on single runs of one seed. Several changes were committed without a clear comparison (v02, the v04 defaults R1/NR/T0R). The agent itself said that the run-to-run spread (±150–200) kept it from proving that later tweaks helped.

**(d) Unusual points.**
- The session ended early, at 45.7 of 60 minutes, after the final 600 s validation.
- Rejected ideas (two-phase, restart rounds) were left in the code as switched-off options instead of being removed. So v05's code still contains the cooperative restart machinery, but it is inactive by default.
- The `replace` move, an ejection of one patient to admit another, is coded `ejection_chain`. The evidence does not settle whether `patient_swap` would fit better.
- The 60 s comparison run with NR=0 at 18.3 min timed out, so the rounds scheme was committed without that baseline.
