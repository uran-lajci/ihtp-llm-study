# Session g09 – summary

**(a) Use of reference solvers and score table.** At min 0.1 the agent computed from `scores.csv` per-solver feasibility counts, the mean ratio to the best cost per instance and the top-4 solvers per instance. i22 had the lowest mean ratio (1.010), all 300 runs feasible, and was first on most medium and large instances. It read i22 fully (min 0.2), the header comments of all solvers (0.4), i24's search part (0.5), and grep'd temperature and sync settings in i17/i18/i09/i23/i19 (4.6). Later it read i18's search loop (5.1) and i17's sync/epoch logic and final local search (24.7–24.8). At 23.3 it also computed i22's seed variance from the score table. It chose i22 as the base and added a few smaller ideas.

**(b) First commit (v01, min 4.3).** v01 is a byte-identical copy of `i22.cpp` (557 lines). It is simulated annealing with 4 cooperative threads and incremental (delta) evaluation. The search starts with no patients scheduled, a random nurse in each room-shift, and mandatory patients penalised (HMAND 20000, HW 1000 per hard unit). Move shares: feasible random placement 15%, close an OT-day 2%, ejection-insert 5%, random day/room/OT/insert/remove move 28%, room/day swaps and replace 10%, nurse moves 40% (single change, two-room swap, block, patient-centric block, block swap of two nurses). The temperature falls from 200 to 0.5, set from the elapsed fraction of the time. The threads adopt the shared global best at 40/60/80/90% of the run.

**(c) Evolution.**
- v02 (14.0): a `feasMove` hard-feasibility pre-check on the random patient moves, used when the state is feasible and T<100; tighter stop margin. On a single-thread run on i22, iterations went up by about 40% (38M→53M).
- v03 (39.7): `finalDescent` on the global best. The nurse part matches i17's final nurse descent; the exhaustive patient relocation part is new. HW and HMAND became configurable from the environment.
- v04 (58.0): writes the least-violating state if no feasible solution was found.
- v05 (70.5): targeted continuity nurse move from i24 (3/18 of the nurse moves); optional half-adoption sync, off by default.
- v06 (89.2): guard for empty compatible-room lists; optional dense sync, off by default.
- v07 (98.7): all environment overrides removed; header documentation.
- v08 (130.8): feasibility pre-checks for the swap and replace moves (`roomCheck`); per-surgeon list in the ejection move.
- v09 (135.0): clamps admission windows to the horizon.
- v10 (166.8): end temperature becomes the `TEND` macro.
- v11 (192.4): comments only.

From v02 to v11 the method codes stay the same, apart from the final polish added in v03.

**(d) Working pattern.** The agent wrote a Python harness (`run.py`, min 4.9) that runs several configurations in parallel and validates each solution. Most comparisons were 60–120 s runs with 1 thread and 2 seeds on 4–8 instances (i04, i08, i12, i16, i17, i22, i26, i29, sometimes i07 and i20). Variants were switched on through environment variables (TE, TS, HW, NK, SYNCH, SYNCM). It checked feasibility with sweeps over all 30 instances: 30 s with 1 thread (54.0), 45 s with 4 threads (98.8) and 20 s (182.6). It also instrumented the cost per move category (99.3, 130.9). It made only three full 600 s runs (i27, i29, i16), with costs 49024, 12211 and 10549. It kept a change when the mean over the 2 seeds was better on most test instances. Rejected: TE=0.2 (helped small instances, hurt large ones), TS=20 (worse on large instances, and both i20 runs were infeasible), HW=300, half-adoption sync, dense sync, and mixed-temperature threads (171.9; reverted at 182.4).

**(e) Unusual points.** The first commit is an unchanged copy of a single reference solver. The agent added little from the other 29: the continuity move (i24), the nurse descent (i17), and a feasibility-filter idea that it attributes to i24/i18 but wrote itself. Several commits (v05, v06) contain experimental options that are off by default. The session ended at about min 202 of 240. The agent's closing summary itself says that the tests were weak (1–2 seeds, short runs).
