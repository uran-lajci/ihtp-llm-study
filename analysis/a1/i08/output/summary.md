# Session i08: how the solver was developed

**(a) The first version (v01, 3.1 min, 354 lines).** One C++ file, written in one go at 2.3 min and committed after one 30 s test. It is a simulated annealing solver with exact incremental (delta) cost tracking of all soft costs. Hard violations are counted with weight 100000. Each room-shift always has a working nurse, so nurse presence and room coverage cannot be broken. The moves never choose an incompatible room. Random days are drawn from the admission window. Capacity, gender mix, theatre and surgeon overtime, and unscheduled mandatory patients are penalised, and only solutions with no hard violations are saved as best (code: `mixed`).
- **Construction:** the patient order is shuffled and then stable-sorted: mandatory patients first, then narrow windows first. Each patient goes to its cheapest day/room/theatre, with random tie-breaks. Optional patients are inserted only if that lowers the cost. Nurses start random.
- **Moves:** 45% single-patient moves (insert if unscheduled, remove an optional patient, new room, new day, day ±1, new theatre, or all three). 10% swap the rooms of two patients. 30% change the nurse of a room-shift. 7% give one nurse up to 12 same-type shifts of a room. 8% swap the nurses of two rooms.
- **Acceptance and temperature:** Metropolis acceptance, with T = 40·(0.3/40)^(elapsed fraction).
- **Threading:** 4 independent threads with different seeds; the best feasible result is written. The run stops 1.5% (at least 1 s) before the limit.

**(b) Evolution.**
- **v02 (8.6 min):** insert, room and day moves now pick the cheapest theatre (BESTOT). Adds a 3% move that exchanges the room sets of two nurses in a shift. Parameters can be set through environment variables. If no feasible solution is found, the last solution is written with a warning.
- **v03 (9.2 min):** adds an 8% move. It exchanges the full slots of two patients, or puts an unscheduled patient in place of a scheduled optional one. With it, 30 s seed 1 went from 6843 to 6641.
- **v04 (12.2 min):** cooperative threads. At 10 points in the run, a thread that is behind reloads the global best. 30 s seed 1: 6641 → 6502. The agent called this the biggest gain.
- **v05 (21.1 min):** `.gitignore` only; the code is identical to v04. A 600 s run gave 6332.
- **v06 (36.5 min):** adds a 17% directed nurse move toward continuity of care, taken from the random nurse change share (30% → 13%). The final 600 s run (seed 11) gave 6223 with 0 violations.

Ideas tried and dropped, all from v04/v05 with two seeds each:
- start temperature T0 15/20/80/100 and end temperature TE 0.1/1.0;
- sync points NSYNC 5/20/40;
- two different move mixes (18.4 and 19.6 min);
- a "best room and theatre for a chosen day" patient move, tried twice (14.1 min, reverted with `git checkout`; 31.1 min at a lower share).

**(c) Working pattern.**
- **Analysis:** it inspected the i08 JSON and the validator's cost functions (0.2–1.2 min). Later it checked bed occupancy against capacity and the theatre minutes needed (11.0 and 13.9 min).
- **Tests:** almost every test was a 30 s run on i08 with 4 threads. It started with seed 1 only, moved to seeds 1 and 2 from 14 min, and used seeds 3 and 4 once (34.1 min). Parameter variants were tested through environment variables. Move variants were tested in `/tmp` copies or as edits that were then reverted. Other instances only got feasibility checks: 10 s runs on i01/i10/i20/i30 (9.2 min) and on i05/i15/i25 (33.6 min).
- **Validation:** it ran the official validator after commits. It made two 600 s runs (20.9–31.0 and 36.5–46.5 min), filling the waiting time with `sleep`.
- **Keeping changes:** it kept a change when the best-of-threads result of a single run, or the two-seed results, looked better than the last numbers. It noted itself that seed noise (about ±100) hides most differences, and that v06 was kept "on weak evidence".

**(d) Unusual points.**
- The agent's reasoning blocks are empty in the log, so reasons come only from commands, commit messages and the closing summary.
- No code was committed after 36.5 min. The session ended at 46.7 min, with about 13 minutes of the hour unused.
- The test at the v02 commit (6843) was worse than an earlier run (6687), but it was committed without comment.
- Because v04 reloads the global best, its thread results are close together (6502–6523), so best-of-4 numbers before and after v04 are not directly comparable.
- The directed move in v06 also draws occupants, whose stay starts on day 0.
