# Session g04: how the solver was built

**(a) Use of the reference solvers and the score table.** In the first minute the agent summarised `scores.csv` with Python: for each instance the best and best median cost and which solver had it, then for each solver the number of instance pairs with infeasible runs and the mean ratio of its median to the best median (0.1 min). i22 stood out: ratio 1.003, feasible in all runs, and best median on 11 instances. At 0.2 min it printed a ratio table for nine strong solvers (i22, i18, i23, i24, i09, i17, i28, i29, i11). It then read all of i22, grepped header comments and temperature/hard-weight/restart settings in all 30 files (0.3–0.4 min), and read the SA loop of i18 (1.2 min), the schedules of i24/i25 (1.4 min), i29 (2.7 min) and i17's nurse moves and final nurse descent (27.9 min). At 3.6 min it listed i22's per-instance spread against the best of all solvers. Its stated choice: i22 is the most robust, weakest on small mostly-mandatory instances (i04, i08, i16) and i29 (closing summary, 198 min).

**(b) First commit (v01, 1.2 min).** v01 is byte-identical to `reference/solvers/i22.cpp`. It is penalty-based SA with full delta evaluation (incremental insert/remove/setNurse and undo). There is no construction phase: all patients start unscheduled (mandatory ones penalised 20000) and every room-shift gets a random working nurse. The moves are feasible re-placement, ejection-chain insertion, OT-day closing, day/room/OT changes, insert/remove, swaps, and five nurse moves (40% of iterations). Acceptance is Metropolis, with the temperature going from 200 to 0.5 exponentially in elapsed time. Hard violations are penalised (HW = 1000), and admission windows and nurse availability are kept by the moves. Four threads adopt the shared global best at 40/60/80/90% of the run.

**(c) Evolution.**
- v02 (27.7 min): the shift count is read from the instance, incompatible rooms are penalised (with a guard for patients with no compatible room), there are per-OT-day patient lists, and a fallback writes the least-penalised solution if nothing is feasible. Options are added but off: restart cycles (CYC), per-thread temperature multipliers, and a best-nurse move (NBEST=0).
- v03 (51.8 min): TE 0.5→0.2, the best-nurse move is switched on (NBEST=30), and a final polish is added: a steepest descent over nurses (after i17's final nurse descent) and over full day/room/OT patient relocation (new). An optional best-room move (PBEST) is added but off.
- v04 (84.8 min): HW and per-thread HWMUL options; defaults unchanged.
- v05 (131.9 min): OTF overtime-weight factor and SYNCDIV options (off; SYNCDIV is the same rule as i18's sync). Feasible on all 30 instances in a 60 s, 1-thread sweep.
- v06 (132.8 min): README only.
- v07 (163.3 min): the final temperature is hedged across threads (even threads 0.2, odd 0.5). This makes the threads a small portfolio.
- v08 (187.7 min): README only.

The code of v08 is v07. All the options the agent tried and rejected remain in the code, switched off.

**(d) Working pattern.** The agent wrote `bench.sh` (2.9 min). It runs instances 4 at a time with 1 thread each, validates every solution, and records the cost. `cmp.py` (27.2 min) gives each configuration's mean ratio to the best configuration per instance. Most tests were 90 s runs on a fixed set of 8 instances (i04 i08 i13 i16 i20 i24 i27 i29), with 1–3 seeds. Later tests were 60 s with 4 threads on 6 instances and seeds 1–2 (84–124 min). Only a few full-length runs were made: 600 s with 4 threads on i16 and i22, one seed per configuration (133–197 min).

Variants were mostly switched by environment variables rather than edits, so rejected ideas stayed in the code as options. The agent kept or dropped them by the average ratio:
- worse and left off: CYC=3, NBEST=100, PBEST=20, HW=300, HWMUL=1,0.3, OTF=0.1, SYNCDIV, TS=50 (TS=50 also left instances infeasible).
- adopted: TE=0.2 and NBEST=30.

The polish was kept on two single-run improvements (i04 2029→2016, i27 55074→55021), even though the 8-instance average with polish (nb30p, 1.0079) was worse than without (nb30, 1.0027). The temperature hedge was adopted on one 600 s i22 run (46222 vs 46829). Two full 30-instance feasibility sweeps were made: 60 s with 1 thread (124–132 min) and 30 s with 4 threads (173–187 min). At the end it checked that a clean clone builds and runs (197.8 min). The agent noted that runs were noisy: two i16 600 s runs with the same settings gave 10743 and 10379.

**(e) Unusual points.**
- After v03 (51.8 min) the default search barely changed. Of the 4 hours, the last ~2 hours were mostly waiting on long runs, and the session ended at ~198 min with time left.
- The agent credits the best-nurse move to i17. Its inner loop does match i17's descent, but i14 (l.247–252) has an almost identical best-nurse SA move, and the log shows no reading of that code.
- Two inactive options copy designs from solvers the agent never names as sources: CYC with reheat (as in i24) and SYNCDIV (as in i18).
- Evidence for most decisions is one or two seeds per instance with differences of under 1%. The agent itself called these "within run-to-run noise".
