# Session i09: how the solver developed

**(a) First version (v01, minute 3.3, 359 lines).** The agent wrote v01 in a single step at minute 2.6 and committed it after one 20 s test. It is a simulated-annealing solver with incremental (delta) cost evaluation for all eight soft costs and an undo log for rejected moves. A full recomputation (`fullCost`) checks the tracked cost at the end of each thread.
- **Construction:** randomized greedy. Patients are shuffled, then sorted with mandatory first and by due day. Each is placed at the cheapest feasible (day, room, OT) with a small random noise. Optional patients are scheduled only if that lowers the cost. Nurses start as a random working nurse per room-shift.
- **Moves:**
  - 30% patient move (change OT, room, day ±1, random day, or all jointly; insert an unscheduled patient; remove an optional one).
  - 10% swap of two patients, or replacing a scheduled optional patient by an unscheduled one.
  - 40% nurse change, half the time extended to a block of that nurse's consecutive shifts in the room.
  - 20% nurse swap between two rooms in one shift.
- **Hard constraints:** room capacity, gender, compatibility, window, OT and surgeon time are always kept. An unscheduled mandatory patient costs 1e6.
- **Acceptance and cooling:** Metropolis acceptance. The temperature falls geometrically with the elapsed time fraction, from 2·W_unsched/10+20 (120 on i09) to 1.
- **Threading:** 4 independent threads with different seeds; the best result is written.

**(b) Evolution.**
- **v02 (14.8):** adds a nurse "tail swap" move (swap two rooms' nurses over a run of days) and environment overrides for NT/T0/T1. It was committed without a same-length baseline.
- **v03 (24.1):**
  - Adds an ejection move: place a patient, eject up to 3 conflicting patients, reinsert them at the best of 12 sampled spots.
  - Adds a two-phase scheme on odd threads, which makes the solver a portfolio. Phase 1 places patients only, on a surrogate cost that replaces the nurse costs by a precomputed lower bound on distinct nurses. Phase 2 optimises nurses only, and phase 3 runs a joint SA starting at T=3.
  - Even threads run joint SA with defaults changed to 20→0.5.
  - The test results were mixed: 150 s runs gave 6731/6697 for joint-only vs 6757/6696 for two-phase.
- **v04 (27.6):** fixes infeasibility on i20, motivated by a multi-instance check:
  - construction ordered by window slack, then size;
  - ejection targets unscheduled mandatory patients;
  - ejection can free an OT or surgeon day.
- **v05 (32.1):** for i16/i28:
  - ejected mandatory patients may stay unscheduled for now;
  - even threads fall back to the two-phase scheme if the greedy start is infeasible;
  - phase 1 is extended while still infeasible.
- **v06 (35.6):** with probability PX=0.4 the joint SA draws only patient moves (about 64% patient moves instead of 40%). Chosen from a PX sweep with seeds 3 and 11.
- **v07 (41.0):** adds an optional restart-from-best phase, disabled by default (RS=0) after 90 s tests showed no gain (6708/6720 vs 6677/6760).

**(c) Working pattern.**
- **Analysis:** the agent read the validator's cost functions (minutes 0.2–1.3) and compared instance sizes. It then checked i09's capacity: 476 bed-days vs 503 demanded (5.4), and rooms full from day 2 to 10 (10.2). It also estimated a continuity-of-care lower bound with a Python script: 462 vs 460 achieved (15.0). From this it concluded that the nurse side was near-optimal and most of the delay cost was unavoidable.
- **Tests:** mostly 60 s single-thread runs (`NT=1`) on i09, four seeds in parallel on the 4 cores. There were also some 30 s 4-thread, 90–150 s and 240 s runs.
- **Feasibility checks:** 20–30 s, 2-thread runs on i20/i16/i28, plus one 12 s single-thread sweep of all 30 instances at minute 27.6. Solutions were checked with the official validator.
- **Tuning:** parameters were exposed as environment variables (T0, T1, PH1, PX, RS, WDELAY, P1T0, …) and swept without code edits.
- **Decisions:** usually made on 1–4 seeds, with differences inside the noise of about ±50 that the agent itself reported. It never ran the 600 s final limit. It stopped at minute 41 with about 19 minutes left.

**(d) Unusual points.**
- The surrogate patient phase with a nurse-continuity lower bound (`computeLB`) is a distinctive idea. The agent kept it only on odd threads (and as an infeasibility fallback), since it did not clearly beat the joint SA.
- Many experimental hooks remain in the final code, off by default: WDELAY (a delay-weight override tested at minute 15.1, which left 31 optional patients unscheduled) and RS.
- At minute 35.4 the PX=0.7 value shown was a stale log from the previous run.
- The final summary states that i20 and i28 were not re-run after the last changes. Some threads still end infeasible on hard instances.
- `restarts` is coded `reheat` for v03+: the phase switches and the phase-1 extensions restart the temperature. This is an interpretation.
