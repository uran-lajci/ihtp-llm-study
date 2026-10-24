# Session i21: how the solver was developed

**(a) First version (v01, minute 6.0, 314 lines).** A single-file C++ simulated annealing solver, written in one go at minute 2.1 after about 2 minutes reading the instance and the validator's cost functions.
- **Construction (randomised greedy):** patients are shuffled, then mandatory patients go first, ordered by due day. Each patient is put at the cheapest (day, room, theatre) if that lowers the cost; optional patients may be left out. Nurses get a random available nurse for each room and shift.
- **Moves:**
  - 45% single-patient moves: change the day, room or theatre, shift the day by one, unschedule an optional patient, or re-place a mandatory one at random.
  - 10% two-patient moves: swap rooms or full assignments, or replace a scheduled optional patient with an unscheduled one.
  - 30% nurse moves: one nurse on a block of 1–10 shifts of a room.
  - 15% nurse swaps: swap the nurses of two rooms over 1–4 days.
- **Cost of a move:** computed incrementally. The agent's summary gives about 1.4 M moves/s per thread.
- **Hard constraints:** capacity, gender, overtime and unscheduled mandatory patients carry a penalty of 20000. Room compatibility, the admission window and nurse availability are never violated.
- **Acceptance:** Metropolis, with T = 60·(1/60)^(elapsed fraction).
- **Threads:** 4 independent threads; the best one is written. The run stops at TL − max(1 s, 1% of TL).

**(b) Evolution.**
- **v02 (12.9):** split hard penalty (20000 for capacity, gender and mandatory; 2000 for theatre and surgeon overtime). The best is stored only when feasible. Room choice prefers a free, gender-compatible bed (90%). The nurse block copies the neighbouring day's nurse (30%). Temperature 20→0.2. Parameters can be set through environment variables.
- **v03 (15.9):** day choice prefers days where the surgeon has time (90%). The replace move picks a patient of the same surgeon (50%). This followed a capacity analysis at 12.8: surgeon time 37320 < demand 41040, and beds are short.
- **v04 (22.3):** optional best-solution sharing between threads, committed switched off. With sharing every 15 s the result was 24804, against 24685 without it.
- **v05 (29.2):** adaptive hard-penalty weight (start 2000, ×1.3 every 50k iterations while infeasible, /1.1 when feasible). Unscheduled mandatory patients weighted ×50. Guards for patients with no compatible room. Final temperature 0.1. Triggered by i12 and i30 ending with one unscheduled mandatory patient.
- **v06 (32.1):** theatre choice prefers a theatre the surgeon already uses that day (70%). Last commit; a 600 s, 4-thread run gave a validated 24245.
- **Not kept:** an attempt from 34.3 to 43.5 made nurse moves target occupied rooms. It scored 25107/25256/24851/25107 against 24776/25072/25161/25043 and was reverted with `git checkout`.

**(c) Working pattern.**
- **Analysis:** the agent inspected the i21 JSON and the validator's cost code. At 12.8 it computed bed, theatre and surgeon capacity against demand.
- **Comparisons:** almost all were single-thread (`NTH=1`), 60 s, seed 1 on i21, run 3–4 at a time in parallel. Each variant is set through an environment variable, so one binary tests several settings. There was one run per setting until v06, which was compared on seeds 1–4 against a rebuild of HEAD.
- **Longer checks:**
  - a 240 s single-thread run (24910);
  - 120 s with 4 threads (sharing test);
  - 200 s single-thread temperature tests;
  - one 600 s final run with 4 threads (24245, seed 7).
- **Feasibility:** checked with the official validator. Other instances (i01–i10, i12, i30) got 10–30 s runs, for feasibility only.
- **What was kept:** settings with the lowest single number. The agent's own summary says seed noise (about ±200) was as large as most effects.

**(d) Unusual points.**
- The session ended at minute 44, about 16 minutes early, without trying further ideas.
- Several committed features are disabled or kept only for experiments: `SYNC`, `HW`, and the `PM*`/`PS*` variables.
- Edits were made with Python string-replace scripts that check (`assert`) the replaced text exists.
- If no feasible solution is found, the current infeasible state is written (seen on i12 before v05).
- v05's `HMIN`/`HSTART` override any `HW` setting after the greedy start.
- The c1/c2 "attempts" are parameter values tested through environment variables, not code edits. The committed code contains them as options.
