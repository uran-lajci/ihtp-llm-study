# Session i29: how the solver was developed

**(a) First version (v01, min 2.8, 372 lines).** A single-file simulated annealing over the whole solution: patients and nurses are searched together, with no decomposition. Construction places only the mandatory patients greedily. The order is a random shuffle, then a stable sort by admission-window length. Each patient goes to the cheapest feasible (day, room, OT), with small random noise added to the cost. If a patient cannot be placed, construction restarts, up to 50 tries. Optional patients start unscheduled, and every room-shift gets a random on-duty nurse. Room capacity, gender mix, compatibility, surgeon time and OT time are never violated: moves that would break them are rejected. The cost is kept per component and updated incrementally when patients are added or removed and when nurses are set. Moves:
- 45%: change a patient's day, room, OT or all three; unschedule an optional patient; or insert an unscheduled one.
- 10%: swap the rooms of two patients.
- 30%: change one nurse.
- 15%: swap the nurses of two rooms in one shift.

Acceptance uses the Metropolis rule. The temperature falls exponentially with elapsed time, T = 30·(0.5/30)^frac. Four threads with different seeds run independently, and only the global best is stored. The run stops at 0.97·tl − 1 s.

**(b) Evolution.**
- v02 (3.8): adds a slot exchange between two patients (which can swap in an unscheduled optional patient), a nurse-block move (one nurse for 1–6 consecutive days) and a nurse change that copies a neighbour's nurse. 30 s on i29: 13154 vs 13829.
- v03 (9.3): temperature changed to 100→0.2, with TS/TE environment overrides. Chosen from 30 s and 120 s runs. A 3 s sweep over all 30 instances then showed i16 and i20 without a feasible solution.
- v04 (11.8): unscheduled mandatory patients get a 1e6 penalty instead of being forbidden, so the method becomes "mixed". Construction no longer fails. Adds a 3% eject-and-insert move (up to 3 blockers, each reinserted at the best of 40 random placements). It was committed although i16 and i20 were still infeasible in 5 s; a later 30 s run on i16 was feasible.
- v05 (14.8): ±1–2 day shifts. 60 s: 12251 vs 12342.
- v06 (19.3): nurse swaps between two rooms over 2–6 consecutive days. Committed even though its single 60 s result (12423) was worse than v05's 12251. The agent gave no comment.
- v07 (23.7): threads that are still infeasible copy the global best at 20/50/80% of the run, and the ejection share rises to 20% while infeasible. Made for i16: all 4 threads became feasible in 10 s.
- v08 (26.4): per-thread start-temperature multipliers 1.0/0.6/1.0/1.6, giving a portfolio. Not compared against a baseline.
- v09 (37.5): stop at tl − max(2, 1%) after the 600 s run of v08 (12046, 0 violations) used only 581 s. Checked only with a 10 s run.
- v10 (37.6): adds a .gitignore; the code is identical to v09.

Three ideas were tried and dropped:
- other temperatures via environment variables (min 15.8–17.8);
- full thread synchronisation at 50/70/85% (min 19.4–22.4; the code stayed in v07 behind SYNC, off by default);
- a "best relocate" move sampling 25 placements (min 25.1, removed at 26.3).

**(c) Working pattern.** The agent first inspected the i29 JSON and the validator's I/O (min 0–1) and wrote the full solver in one step (min 2). After v02 it analysed capacity with Python: bed-days, OT and surgeon capacity per surgeon (min 3.8), and a lower bound of 14 unscheduled optional patients (min 12.5). It tested almost only on i29, with 4 threads and mostly seed 1:
- 30 s runs early, then 60 s runs;
- one 120 s run and one 600 s run (seed 42, in the background, min 27–37);
- short 3–20 s runs on other instances (all 30 at min 9.3; i16, i20, i01, i05, i13 and i27 later) to check feasibility.

Every result was checked with the official validator. It decided from single runs with one seed. A change was kept when the cost was lower or when feasibility was fixed. It noted that run-to-run variation of about ±150 made 60 s tuning unreliable. It stopped working at 37.8 min of the 60 available.

**(d) Unusual points.**
- v06 was committed after a test that came out worse than v05.
- v04 was committed while the failing instances were still infeasible.
- The final code commit (v09) never got a full 600 s run; the reported 12046 comes from v08.
- The OT choice prefers a theatre the surgeon already uses that day.
- v07 keeps unused sync code behind an environment switch.
- The session ended early, at min 37.8, with about 22 minutes unused.
