# Session g05: how the solver was built

**(a) Use of the reference solvers and the score table.** In the first minute the agent summarised `reference/scores.csv` with Python (0.1 min). For each instance it listed the four best solvers by mean cost. It then ranked all 30 solvers by the mean ratio to the per-instance best, counting infeasible runs separately. i22 came first (ratio 1.0025, every run feasible), ahead of i23 (1.0096) and i18 (1.0106). At 0.2 min it compared i22, i17, i18, i24, i25, i23 and i09 on every instance. It read the full i22 source (0.3 min), the leading comment lines of every solver (0.4 min), the search part of i25 (0.7 min), and grepped the temperature settings of all solvers (0.8 min). At 1.0 min it copied i22 unchanged as its base. Later it read i18's search loop, i24's SA and cycle control, i17's final nurse descent (1.5–1.6 min), i25's hard-weight handling (26.6 min) and the rest of i24's loop (35.8 min). At 35.5 min it built i25 and ran it against its own v04 on i04/i29/i07/i25 (60 s, 1 thread). It chose the base on overall rank and robustness, not on per-instance wins.

**(b) First committed version (v01, 1.4 min).** v01 is i22.cpp with the hard-coded 3 shifts replaced by `NS`. Everything else is i22's single-phase simulated annealing:
- **Start:** no patient scheduled except occupants, and a random working nurse in every room-shift.
- **Cost:** hard violations are penalised (1000 per unit, 20000 per unscheduled mandatory patient), and all moves are evaluated incrementally.
- **Moves (shares out of 100):**
  - 15%: feasible random relocate
  - 2%: closing an OT-day
  - 5%: ejection insert
  - 28%: single-patient day/room/OT/remove/insert
  - 10%: two-patient swaps
  - 40%: nurse change/swap/block moves
- **Acceptance and temperature:** Metropolis acceptance. The temperature falls geometrically in elapsed time from 200 to 0.5.
- **Threads:** 4 threads, each adopting the global best at 40/60/80/90% of the time.

**(c) Evolution.**
- **v02 (11.7):** final polish of the global best: i17-style nurse descent plus best reinsertion of each patient. Also an optional best-reinsert SA move (BP), off by default.
- **v03 (21.0):** separable, faster best reinsertion; per-surgeon list in the ejection move; per-thread temperature multipliers (TSM, neutral by default).
- **v04 (34.9):** violation-targeted moves (the reservoir sampling is copied from i25) and stuck detection (adopt the global best or reheat). Prompted by an infeasible i16 run in the temperature sweep.
- **v05 (45.2):** optional reheat cycles (FMAIN/NCYC/T0R) and per-thread temperature pairs (TSP), both off by default.
- **v06 (54.2):** only schedulable patients are sampled; least-violating fallback output.
- **v07 (66.0):** speed after a gprof profile: incremental room-day updates, fused nurse load, splitmix64 RNG.
- **v08 (82.5):** random single-patient moves that would break OT, surgeon or room limits are rejected before they are applied.
- **v09 (86.2):** ejected patients that cannot be placed get a full first-fit scan of their window.
- **v10 (142.4):** an extra ejection-insert move with 3% probability (EJX=300).
- **v11 (154.0):** design comment only.

The search framework, acceptance, cooling, construction and threading never changed in their default behaviour.

**(d) Working pattern.** The agent tested with a shell harness (`run.sh`) that runs 4 single-thread processes in parallel, validates each solution with the official validator and prints a summary. A comparison script gives the mean ratio to the best reference mean.
- **Run length and instances:** almost all tests were 60 s, 1 thread (NTH=1), seed 1. Early tests used a 12-instance subset (i04 i08 i09 i12 i15 i16 i17 i20 i22 i25 i27 i29). From v07 on it ran all 30 instances.
- **Other tests:**
  - 4-thread runs only for the portfolio test (39.2 min)
  - 300-s runs only for reheat cycles (44.9 min)
  - seed 2 only for the EJX decision (119–138 min)
  - one 600-s, 4-thread run each on i22 (45625, 149.8 min) and i29 (12029, 192.5 min)
- **Final check:** 45-s, 4-thread runs on all 30 instances, all feasible (181.9 min).
- **How it decided what to keep:** new ideas were added behind environment variables with defaults that leave the behaviour unchanged. A default was changed only after a lower mean ratio; EJX was the only parameter changed, from 0 to 300. Several commits (v02, v03, v05, v06) were made after only a sanity run.
- **Dropped attempts:**
  - temperature variants (10.2, 28.7 min)
  - BP=30/150/100 (16.6, 86.2 min)
  - TSM portfolio, which hurt i16 (39.2 min)
  - reheat cycles (44.9 min)
  - MVR=85 (103.4 and 146.4 min)
  - EJX=600 (111.2 min)

**(e) Unusual points.**
- The agent wrote almost no prose between commands. Its reasons have to be inferred from commands, results and commit messages; where they cannot be, `changes.csv` says `unknown`.
- **Source credits vs. code:** the v11 header and the closing summary credit some parts to other solvers, and the code only partly bears this out:
  - **Stuck detection and reheat, credited to i25:** i25 has adaptive hard weights instead, so I list this part as new.
  - **Exhaustive first-fit reinsertion, credited to i18/i24/i25:** those solvers reinsert ejected patients with a few random tries.
  - **Confirmed:** the violation-targeted sampling (i25) and the nurse descent (i17) do match the code.
- **Inactive code in v11:** TSM, TSP, FMAIN cycles, BP and MVR are still in the final version but off by default.
- **Reconstructed test results:** the v04 portfolio and cycle tests and some later runs were killed before they finished. Their results are partial.
