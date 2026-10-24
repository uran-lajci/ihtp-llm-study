# Session i19: how the solver developed

**(a) First version (v01, min 3.6, 453 lines).** The agent wrote one C++ file containing simulated annealing over patients and nurses, with delta evaluation, in a single step at min 2.9. It compiled and was validated at min 3.4: 45678 after 20 s, feasible.
- **Construction:** patients are shuffled, then stable-sorted (mandatory first, narrow admission window first). Each patient goes to the best-delta day and room, using the best operating theatre (OT) for that day. Optional patients are inserted only if this lowers the cost. Every room-shift, including empty rooms, gets a random available nurse, so the "uncovered room" constraint can never be broken.
- **Moves:** 50% are nurse moves: a random nurse, a swap between two rooms, or one nurse carried over 1-6 same-type shifts. The other 50% are patient moves: insert, remove, room, OT, day ±1-2, random relocate, room swap, day swap, or a scheduled optional patient replaced by an unscheduled one.
- **Acceptance:** Metropolis, with T = 60·(0.5/60)^(elapsed fraction).
- **Hard constraints:** room capacity and gender mixing are penalised at 2000; OT and surgeon overtime at 40 per minute. Room compatibility, admission windows and mandatory admission are never violated.
- **Threading:** 4 independent threads; the best feasible solution is kept.

**(b) Evolution.**
- **v02 (9.9):** 20 phases. After each phase every thread copies the best thread's current state (cooperative). The start temperature drops to 30 after a 60 s single-thread sweep. Fixes the diagnostic full recount, which had disagreed with the running cost.
- **v03 (14.1):** a greedy nurse repair inside patient moves (75%) for continuity of care; nurse moves prefer occupied rooms.
- **v04 (20.8):** prompted by i16 staying infeasible (surgeon overtime). Adds an adaptive multiplier on hard deltas, swap partners taken from the same surgeon, and an optional room exchange in day swaps. i16 was still infeasible when committed.
- **v05 (23.6):** HWMAX becomes a parameter; behaviour is unchanged.
- **v06 (24.7):** a targeted nurse change and a multi-day nurse block swap between two rooms.
- **v07 (26.6):** the replacement move may shift the newcomer's day by up to ±2.
- **v08 (27.9):** overtime penalty 40 → 200. This made i16 feasible; i28 was then feasible in a 30 s, 4-thread run.
- **v09 (35.6):** a compatibility matrix and a targeted partner choice for room swaps.
- **v10 (47.8):** a final first-improvement polish (nurses per room-shift, rooms per patient) on each thread's current state after SA.
- **Uncommitted attempts:** NR 30/70 and 35/65, REPALL=1 and TS=10 (all environment settings), and a day move with a 30% room change (min 35.7, reverted with `git checkout`).

**(c) Working pattern.**
- **Analysis:** read the validator's cost functions (min 0.2-0.4) and printed instance statistics for several instances. It then checked i19's surgeon demand against capacity (min 3.5), and in a 120 s solution looked at bed use per day, the unscheduled patients and surgeon loads (min 8.3-8.5).
- **Parameters:** almost every option was exposed as an environment variable (TS, TE, NT, PH, NR, REP, HWMIN, WCAP, ...). This allowed sweeps without editing the code.
- **Test runs:** mostly 4 parallel single-thread runs (NT=1) of 30-60 s on i19, with different seeds or settings. i16 was the feasibility test case. Short 10 s single-thread runs on all 30 instances were made twice (min 15.4 and 27.7), with feasibility checked in the validator.
- **Longer runs:** 150 s, 4 threads → 43499 (v08 binary, min 31.7-34.3). 600 s → 43088 in 581 s (v09, min 36.8-46.9).
- **Decisions:** usually from 2-4 runs per setting, with no statistics. The closing summary admits most differences were "within run-to-run noise".
- **Feasibility over cost:** v08 was kept even though its i19 result was slightly worse (44785 vs 44595, one seed), because it made i16 feasible.

**(d) Unusual points.**
- The agent sent no text between tool calls. Its reasons can only be inferred from commit messages, its analysis commands and the closing summary.
- Several commits were not compared with their predecessor:
  - v07 was committed with an equal or slightly worse mean.
  - v09 had no A/B test.
  - v10's polish was only checked for feasibility, and the 600 s run was made one version earlier.
- v10 polishes the current state rather than the best saved one. Room moves are kept only if the solution has no hard violations. Nurse changes cannot create hard violations in this model, so they are kept on cost alone.
- The commit message "ejection variant" (v07) describes what is really a one-for-one replacement move, not an ejection chain.
- The agent itself notes that a shift with no available nurse would crash the solver.
