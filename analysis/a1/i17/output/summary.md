# Session summary: IHTP solver for i17 (8 commits, v01–v08)

**(a) First version (v01, minute 3.1, 394 lines).** A C++ simulated annealing solver with incremental (delta) cost bookkeeping per room-day, nurse-shift, theatre-day and surgeon-day. Every room-shift always has a working nurse, so rooms are never left uncovered. Construction is randomised greedy: patients are shuffled, then mandatory patients go first, ordered by due day. Each patient is placed at the cheapest feasible day/room/theatre. Optional patients are placed only if that lowers the cost. Then each occupied room-shift gets its best nurse. Move mix:
- 45% single-patient moves: change room, theatre or day (±1 or random), full relocation, insertion of an unscheduled patient, or removal of an optional one.
- 10% room swap between two patients on the same day.
- 5% replacement of a scheduled optional patient by an unscheduled one.
- 40% nurse moves: one shift, or the same shift type over up to 6 days.

Acceptance is Metropolis. The temperature falls geometrically with elapsed time, from 300 to 1. Any hard violation is rejected. An unscheduled mandatory patient costs only a penalty of 200000. Four threads run independently and the best result is kept. The stop margin is max(1.5 s, 1%) of the time limit. First test (60 s on i17): 43960, feasible.

**(b) Evolution.**
- **v02 (7.6):** Adds a swap of the slots of two patients with the same surgeon. The replace move now favours the same surgeon. Hard violations are now penalised (HW=300) instead of rejected. T0 lowered to 100. Choices came from 60 s single-thread sweeps (T0, HW) and an analysis showing that surgeon s4's demand far exceeds its capacity.
- **v03 (9.8):** Cooperative threads. There are 8 epochs, each ending with a barrier. At each barrier, a thread adopts the global best if it beats its own best, or if its current cost is more than 2T above its best. Adds a nurse swap between two rooms.
- **v04 (18.5):** Adds targeted pickDay (a day where the surgeon still has time) and pickOT (a theatre already used by the surgeon, or already open). T0/T1 changed to 20/0.7.
- **v05 (22.4):** 50/50 split between nurse and patient moves. Adds a targeted nurse move that reuses a nurse already on the patient's stay.
- **v06 (24.2):** Adds an ejection move: a patient takes the day of a same-surgeon patient, who is moved or unscheduled. Committed with EJ=3, a weight that was never run; only EJ=5 and 15 were tested.
- **v07 (27.1):** Fixes a barrier deadlock at the end of the run (arrive_and_drop).
- **v08 (37.2):** Adds a final nurse descent on each thread's best solution. Only a 10 s run before committing.

Final results: 600 s, 4 threads, v06 code: 39905. With v08 and T0=12: 39960. Both had 0 violations.

**(c) Working pattern.**
- **Analysis:** Before coding (minutes 0.3–1.3) the agent read the instance JSON and the validator's cost functions. It then used Python to analyse i17: bed and OT capacity against demand (3.2), unscheduled patients by surgeon and surgeon capacity against demand (6.1, 12.4), and daily bed occupancy and release days (22.4).
- **Testing:** Almost all tests were 60 s runs on i17 only, with one thread (NT=1), launched as 4 parallel processes. Parameters were set through environment variables (T0, T1, HW, NP, EJ). Usually 2–4 seeds per setting (often seeds 1–2 or 1–4).
- **Other runs:** There were also some 4-thread runs: 60 s (9.7), 150 s (12.5, 14.6) and two 600 s runs (26.3, 37.2). Other instances were checked only once for feasibility: 30 s runs on 8 instances (7.7), plus 1 s runs on i17 and i30 (27.0).
- **Deciding:** The agent picked the setting with the lower final cost from these few seeds, usually without written reasoning. The two temperature sweeps after v06 (attempts c6, c7) did not change the defaults. Every code edit was committed; no reverted code edits appear in the log. The only uncommitted attempts are parameter trials through environment variables.

**(d) Unusual points.**
- The agent stopped at minute 47.5 of 60 and did not use the remaining time.
- The 39905 reference run used the v06 code (the binary was built at 26.3, before v07 and v08). The final committed v08 was run for 600 s only with T0=12.
- A 1 s run on i30 gave an infeasible solution (1 violation). The agent noted this as acceptable because final runs use 600 s.
- Whether 4-thread epoch synchronisation helped was never compared like-for-like. The v03 run (41755, 4 threads) was compared with earlier 1-thread runs.
- EJ=3 (v06) and the v08 descent were committed without a direct comparison.
