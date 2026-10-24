# Session i28: how the solver was developed

**(a) The first version (v01, 4.8 min, 372 lines).** A single file with simulated annealing and incremental (delta) cost evaluation. To build the first solution, all patients are shuffled, mandatory patients go first, and each is inserted greedily at its best day × room × theatre (full enumeration, random tie-break). Nurses start at random. Room compatibility and admission windows are always respected. Room capacity, gender mix, theatre and surgeon overtime, and unscheduled mandatory patients are penalised with weight 20000 (`mixed`). Move shares:
- 40% relocate a patient (day, room and/or theatre; this also inserts unscheduled patients and, 1 time in 20, removes an optional one);
- 8% change a patient's day, then kick other patients of the same surgeon or theatre that now cause overtime;
- 7% swap the rooms of two patients (sometimes their days too);
- 15% change one nurse, 12% swap nurses between two rooms, 18% assign one nurse to a block of 2–19 shifts.

Acceptance is Metropolis. The temperature depends on elapsed time: T = 30·(0.3/30)^frac. Four threads run independently and the best feasible result is kept. Before the commit, a 20 s run on i28 had only 1 of 4 threads feasible (79140).

**(b) Evolution.**
- **v02 (8.8 min):** two-phase construction. Mandatory patients are placed greedily (tightest window first). A hard-only SA then runs until no violations remain. Optional patients are added only where they cause no violation, then the full SA runs. Penalty weights were split (5000 room, 1000 overtime). Added a same-surgeon day swap. Before this, an adaptive overtime weight was tried at 5.8 min and switched off (all threads infeasible). Result: all 4 threads feasible (77657 best, 20 s).
- **v03 (10.2):** fix for room incompatibility in the new swap, found on i15/i30.
- **v04 (17.4):** temperature 200→0.5 chosen from a T0/T1 sweep (30 s runs, one seed). Phase 1 now repeats in windows of up to 8 s. Added a nurse-continuity move.
- **v05 (18.3):** a "replace" move: an unscheduled optional patient takes a scheduled optional patient's slot, same surgeon (30 s best 77308 vs 77347).
- **v06 (20.5):** threads cooperate. At barrier checkpoints every thread takes the global best (best 76598 vs 77308).
- **v07 (22.9):** 10 checkpoints instead of 4.
- **v08 (33.9):** robustness guards.
- **v09 (37.6):** uses more of the time limit.
- **v10 (37.9):** .gitignore only.

The method stays SA with the same move set from v05 on. Nothing was committed after 37.9 min.

**(c) Working pattern.** The agent first read the validator's cost functions and compared instance sizes. It then analysed i28 in Python: surgeon time against mandatory surgery time (3.6 min) and how many optional patients can fit at most (4.7 min). This analysis led to the feasibility phase.

Testing:
- Almost all tests were on i28 with 4 threads, 20–30 s runs, mostly seed 1. Decisions were based on the per-thread and best costs of one or two runs.
- Other instances got short 8–15 s feasibility checks (i05, i15, i30, then i01–i25 at 18.2 min).
- One stash-based A/B test compared v06 and v07 at 21.6 min, on different seeds.
- Changes were edited in with Python string-replace scripts.
- Longer runs: one of 120 s (76364), and two of 600 s (v07 76059 at 33.2 min; final v10 75860 at 48.1 min). The agent waited for these with repeated `sleep` calls, which took most of the time after minute 23.

Changes were kept when a single short run looked better, or with no comparison at all (v08, v09). In its closing summary the agent admitted that seed noise of a few hundred makes its temperature tuning inconclusive.

**(d) Unusual points.**
- v02 still contains dead code for the adaptive penalty (`if (false)`).
- The T0/T1 overrides through environment variables remain in the final solver.
- Synchronisation works through `std::barrier` checkpoints that every thread must reach. Phase 1 is excluded from the checks inside the loop, and leftover checkpoints are run after the SA ends.
- The best solution is only updated when there are no violations, so a thread can return no solution. v01 handles this with a fallback.
- The validator calls at 12.0 and 30.9 min failed because the solution file was not written yet.
- The session ended at about 48 min, with 12 minutes left unused.
