# Session i30: how the solver was developed

**(a) First version (v01, 3.5 min, 387 lines).** One C++ file. It runs simulated annealing on 4 threads that never exchange solutions; the best of the 4 results is written at the end.
- **Construction:** greedy and randomised. Mandatory patients come first, then patients by width of admission window, with random tie order. Each patient goes to the (day, room, theatre) with the lowest cost change, but only if that change is negative, so optional patients are added only when they lower the cost.
- **Cost evaluation:** incremental (delta), using counters per room-day, room-shift, nurse-shift, theatre-day and surgeon-day, with undo/rollback. A full recount at the end checks the running total.
- **Hard constraints:** penalised at 20000 per unit (200000 per unscheduled mandatory patient). Room compatibility and admission windows are kept by how the moves are generated, so the coding is "mixed".
- **Patient moves (40% of moves):** insert, room change, new day, day ±1, theatre change, drop an optional patient, swap rooms or days of two patients.
- **Nurse moves (60%):** change the nurse of a room-shift, swap the nurses of two rooms, extend one nurse over 1–6 consecutive days in a room.
- **Acceptance and temperature:** Metropolis rule. T = 30·(0.3/30)^(fraction of time elapsed). The search stops about 2% of the limit (plus 0.5 s) before the time limit.

**(b) Evolution.**
- **v02 (6.8 min):** "replace" move: an unscheduled patient takes the slot of a scheduled optional patient. Swap partners are often taken from the same surgeon. Result: 30 s best 39243 → 38236.
- **v03 (11.0):** bestOT() picks the cheapest theatre for a day. Not better in the single 30 s test, but committed after 8 s feasibility checks on 8 instances.
- **v04 (14.8):** the replace move becomes more random. The patient-move share becomes a parameter (PP sweep, default kept at 40).
- **v05 (17.9):** nurse block swap over 2–8 days. Temperatures 80→0.4, chosen after argument sweeps.
- An attempted "best nurse" move was reverted (19.8–20.6).
- **v06 (23.3):** at 70% of the time all threads restart from the overall best. Result: 60 s 38160 vs 38239 without the restart.
- A 5-segment schedule was tried and dropped (23.4).
- **v07 (26.0):** synchronisation at 70% and 90%.
- **v08 (33.5):** adaptive overtime penalty. The penalty for theatre and surgeon overtime goes down while there is no overtime (floor 10, after a floor of 2 tested worse) and goes up otherwise. Only overtime-free solutions are saved as best.
- Extending the adaptive penalty to room capacity was tried and reverted (34.4–36.5).
- The final 600 s run of v08 gave 37260, feasible (minute 47.5).
- The method codes for construction, search, acceptance, cooling, evaluation and decomposition never changed. Only the moves, the restarts/threading (from v06) and the penalty handling (v08) changed.

**(c) Working pattern.**
- **Analysis:** the agent first inspected the i30 JSON and the validator source (0.8–0.9 min), then wrote the whole solver in one go. Between changes it ran short Python analyses of instance or solution bottlenecks:
  - bed and surgeon capacity (5.8 min)
  - surgeon slack and unscheduled patients (13.8)
  - lower bound on excess nurse workload (16.7)
  - free beds per day (20.6)
- **Tests:** almost all comparisons were single runs on i30 with 4 threads: 30 s with seed 1 up to minute 20, then 60 s with seeds 1, 2 or 3.
  - It compared the thread bests, or their mean, by eye.
  - Seeds were not always the same across compared variants (v07 was tested on seed 2 against v06 on seed 1).
  - Parameters were tuned through command-line arguments without recompiling (temperatures, PP, segment split, ADAPT).
- **Feasibility checks:** short runs (3–10 s) on other instances, checked with the official validator (minutes 9.9, 26.1, 33.4).
- **Keeping changes:** a change was committed after one test that looked as good or better. Rejected edits were undone with `git checkout`.
- The agent admitted in its summary that differences were "within that noise" of a few hundred points.

**(d) Unusual points.**
- The agent stopped developing at 36.6 min of the 60 available. It spent minutes 36.6–47.5 on one full 600 s run and finished at 47.8 min.
- The agent's thinking is not in the log, so reasons are mostly inferred from commit messages, from the preceding analysis and from the closing summary.
- v03 was committed although its test result was not better than v02.
- In v03–v08 the replace move checks `d != adm[q]` after `q` has been unscheduled, so the theatre is always re-chosen by bestOT. This is visible in the code, not something the agent mentioned.
- The final summary describes the start as "tightest admission windows first", which matches the code. Its list of improvements also matches the commits.
