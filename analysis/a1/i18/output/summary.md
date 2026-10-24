# Session i18: how the solver was developed

**(a) First version (v01, min 6.5, 453 lines).** One file. Simulated annealing on 4 independent threads (different seeds); the best thread result is written at the end. The time limit used is 0.97·limit − 1 s. Construction is randomized greedy: patients are shuffled and then stable-sorted with mandatory patients first, by due day. Each patient goes into its cheapest feasible (day, room, OT) slot, but an optional patient is placed only if that lowers the cost. Nurses start from a random rotation of the working nurses in each shift, so every room is covered in every shift. Costs are updated incrementally (add/remove person, set nurse). Room compatibility, capacity, gender, OT and surgeon limits are checked before every move and never broken. Unscheduled mandatory patients are penalised with BIGM = 10^6. Moves, share out of 100:
- nurse change: 45 (half of these take the nurse of the adjacent shift)
- nurse swap between two rooms: 7
- insert: 8
- remove optional: 4
- replace a scheduled optional patient by an unscheduled one: 6
- relocate a scheduled patient (room, OT, day ±1–2, or fully random): 22
- swap rooms of two patients: 8

Acceptance is Metropolis. The temperature falls exponentially from 30 to 0.5 with the elapsed time fraction.

**(b) Evolution.**
- v02 (7.8): adds a day swap between two patients of the same surgeon, plus a surgeon-day ejection insert with refill. 30 s on i18: 40262 → 39390.
- v03 (11.6): temperatures set to 500/0.2 (env TS/TE) after seven one-seed 30 s runs (best 38853).
- v04 (16.9): adds a general ejection move (place any patient, remove optional patients blocking surgeon or room, reinsert them). Compared against v03 on seed 2.
- v05 (18.5): threads cooperate. They sync 5 times through a barrier; even-numbered threads (all threads at the last sync) restart from the global best. The run loop was fixed so that all syncs complete.
- v06 (19.9): move weights can be set by env (PD/PE/PE2); the defaults are unchanged.
- v07 (30.6): adds a block nurse move (one nurse on a room for 2–7 days in the same shift type) and guards for patients without a compatible room.
- v08 (31.3): the block move reuses the neighbouring day's nurse half of the time; length 1–7.
- v09 (35.3): weights of the day swap, eject and general eject moves raised to 20/20/25. This is the final version: 600 s on i18 gave 38219, feasible.

**(c) Working pattern.**
- **Analysis.** The agent began with Python summaries of i18 (sizes, mandatory count, capacity versus demand, surgeon time) and grepped the validator for exact semantics (min 0–1.3). After v01 it analysed its solution's surgeon usage (min 6.6): every surgeon was booked to the minute. This drove the surgeon-oriented moves.
- **Testing.**
  - Almost all tests were single 30 s runs on i18 with 4 threads and one seed. The seed changed between steps (1, 2, 3, then 5 for 100 s runs), so most comparisons are across one run each.
  - Same-seed comparisons were made only for v04 (old build via git stash, seed 2) and for the v09 weights (100 s, seed 5, env vs defaults).
  - Every solution was checked with the official validator.
  - Feasibility was checked on other instances with 8–10 s runs: i01/05/10/22/27/30 at min 11.6 and i02/07/13/21/25/29 at min 37.0.
  - There were two 600 s runs (v06, seed 7: 38256; v09, seed 11: 38219). A 120 s run of v03 gave 38740.
- **Decisions.** Changes were kept whenever the one run beat the previous number. Parameters were tuned through environment variables, and the defaults were changed only after a confirming run (move weights confirmed at 100 s, min 33–35). In its summary the agent itself said the seed noise is about ±150 and its move-mix tuning is rough.

**(d) Unusual points.**
- No code edit was reverted. The only dropped variants were env-parameter settings: min 18.6, and PE2=40/PE=30/PD=30 at min 35.3, which was worse.
- The v05 barrier sync needed a loop-exit fix within the same commit; the agent gave no stated reason for it.
- The agent stopped at min 48 with about 12 minutes unused, after the final 600 s verification run.
- In v07 the new block move took its share from insert (8 → 4), nurse change and nurse swap. The commit message mentions none of these share changes. A global sed also left a redundant `cr.empty() ? -1 : (cr.empty() ? -1 : ...)` in the replace move.
- It is unclear from the files whether the cooperative sync helped by itself. It was tested with one 30 s run per variant on different seeds.
