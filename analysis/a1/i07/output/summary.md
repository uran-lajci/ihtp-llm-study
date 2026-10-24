# Session i07: how the solver was developed

**(a) First version (v01, minute 2.9, 330 lines).** A single-file simulated annealing with delta evaluation and 4 threads.
- **Construction:** mandatory patients get a random day in their window, a random compatible room and a random theatre. Optional patients start unscheduled. Each room-shift keeps the previous day's nurse when she works, otherwise gets a random working nurse.
- **Moves:**
  - 45% single-patient move: change day, room or theatre, or day+room+theatre, or room+theatre. Unscheduled patients are inserted; scheduled optional patients are removed with 10% chance.
  - 10% swap of the rooms or the days of two patients.
  - 25% nurse change.
  - 20% nurse block of 1–7 shifts.
- **Hard constraints (mixed):** room compatibility, admission window, mandatory admission and nurse presence hold by construction. Capacity, gender mix, theatre overtime and surgeon overtime are penalised with weight 3000.
- **Acceptance and cooling:** Metropolis acceptance. The temperature is T = 30·(0.3/30)^(elapsed fraction).
- **Threads:** independent, with different seeds. Only the global best feasible solution is shared, and it is written at the end.
- **First result:** the first 20 s run on i07 gave 5154 (validated feasible).

**(b) Evolution.**
- **v02 (8.8 min), "continuity moves":** adds a nurse swap between two rooms in one shift and a block that gives one nurse a patient's room for the whole stay. Single nurse changes now also reuse the neighbouring day's nurse. Tmax and Tmin can be set by environment variable.
- **v03 (17.4 min):**
  - Day moves become ±1 day half the time.
  - The theatre is chosen among those the surgeon already uses that day.
  - Default Tmax goes from 30 to 15.
  - A sync with the global best is added but is off by default, so threads stay independent.
- **v04 (32.9 min):** aimed at infeasible instances (i24, i28) where surgeon overtime remained.
  - Day choice targets days with spare surgeon time.
  - Same-surgeon day+theatre swap.
  - Eject move that unschedules optional patients of the same surgeon to make room (an ejection chain).
  - Two nurses can swap all their rooms in a shift.
  - Sync is on by default: every 20 s a thread that is behind adopts the global best, which makes the search cooperative.
  - Stopping margin changes from 1.5 s + 2% to 2 s + 0.5% of the limit.
- **v05 (39.6 min):**
  - While no thread is feasible, a thread restarts from a new random solution every 30 s.
  - Cooling only starts once the thread first reaches feasibility.
  - Result: i28 became feasible (81624). i07 60 s gave 5000.
- **v06 (40.1 min):** input guards only (empty room list, inverted or out-of-horizon windows). It was committed after only a compile check.

**(c) Working pattern.**
- **Problem analysis:** the agent read the validator source and looked at the i07 sizes and records (minutes 0.6–1.1). It wrote the whole solver in one step and then iterated with Python string-replace edits.
- **Tests:**
  - Mostly 60–150 s runs on i07 with 1 thread (NTH=1), 2–4 runs in parallel, comparing old and new binaries on 1–2 seeds each.
  - The validator was used regularly.
  - Parameters were swept through environment variables: TMAX/TMIN (min 3–6), Tmax 6/Tmin 0.15 (min 20.3, dropped), and the hard weight HW (min 27.7 and 35.9, dropped).
  - It screened all 30 instances with 15 s, 1 thread (min 23.1). It then diagnosed the infeasible ones with DBG output listing the remaining violations per surgeon-day, and with Python analysis of surgeon load.
- **Decisions:** what was kept depended on small samples (often 2 seeds) or on feasibility outcomes. Moves were committed in bundles, so changes inside a commit were not tested separately; for example, the nurse swap-all move in v04 was never tested on its own.
- **Final run:** one 600 s run on i07 (min 39.6–49.9) gave 4954, validated with 0 violations.

**(d) Unusual points.**
- **Final run used v05, not v06:** the 600 s run used the binary built from v05 code. The final commit v06 only got a 5 s check (5197, feasible).
- **Summary miscounts the screen:** the closing summary says 25 of 30 instances were feasible in the 15 s screen. The log shows 7 infeasible (i06, i15, i16, i20, i24, i27, i28), so 23 were feasible.
- **Session ended early:** the agent finished at about 50 min, leaving about 10 minutes unused.
- **Threads converged:** all four threads ended on the same 4954, which the agent itself attributes to the 20 s sync.
- **Mandatory term never active:** the mandatory-unscheduled term is kept in the hard count, but it can never be non-zero because mandatory patients are never removed.
