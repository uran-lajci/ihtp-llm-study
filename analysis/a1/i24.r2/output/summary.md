# Session i24: summary of solver development

**(a) The first solver (v01, min 4.2, 502 lines).** A single C++ file with simulated annealing and incremental (delta) cost evaluation. `insertP`/`removeP`/`setNurse` update counters for room-day, nurse load, patient-nurse counts, OT and surgeon load, and return the cost change. `fullCost()` recomputes the cost from scratch as a check. *Construction:* nurses are assigned at random to every room-shift. Occupants are inserted, then patients by greedy best insertion: each takes its cheapest feasible (day, room, OT). The patient order is shuffled, then stable-sorted with mandatory patients first, by due date. *Moves*, chosen with fixed probabilities:
- 45% single-patient move: insert if unscheduled; otherwise remove an optional patient, or change room, OT, day (±1–2) or a random day+room(+OT).
- 3% ejection insertion: free a slot by removing up to 3 optional patients, without reinserting them.
- 7% room swap of two patients.
- 20% nurse change.
- 10% nurse swap between two rooms in the same shift.
- 15% one nurse for 2–7 consecutive days of a room and shift type.

*Acceptance:* Metropolis, with T = 30·(0.3/30)^(elapsed fraction). *Hard constraints:* capacity, gender, compatibility, OT and surgeon time and admission window are checked before each move is applied. An unscheduled mandatory patient costs 100000. *Threads:* 4 independent SA runs; the best result is written once at the end (stop at 0.97·tl−1 s). Before the commit the agent made two changes inside the same version: at min 3.6 it fixed the occupant cost not being counted (the greedy cost 443795 had not matched the check 444129), and it added the ejection move.

**(b) Evolution.**
- v02 (5.8): the ejection move may also eject mandatory patients, and ejected patients are reinserted at random. Mandatory patients are ordered by admission-window width. This gave the first feasible i24 solution (36806, 30 s).
- v03 (6.8): new move that swaps day and OT (optionally room) of two patients of the same surgeon. 35001.
- v04 (10.2): targeted continuity-of-care nurse move; T0 and T1 can be set by environment variables. The test gave 35242, worse than v03's 35001, but the agent committed without comment.
- v05 (12.8): cooperative threads. At 15 points in the run, threads behind the global best reload it. 34999 (30 s); 34426 (120 s).
- v06 (24.3): `pickOT` biases the OT choice toward theatres the surgeon already uses or that are already open. T0 goes from 30 to 60, after a sweep of 6 (T0, T1) settings in 60 s runs.
- v07 (34.9): `pickOT` is also used in the OT-change move; the solution file is written at sync points; stop at tl−max(1.5, 1%·tl).
- v08 (37.3): optional reheating cycles (env CYC), off by default. CYC=3 gave 34820 vs 34707 for CYC=1.
- v09 (47.7): only a .gitignore; the code is identical to v08. A 600 s run of this code (seed 7) gave 34138 with 0 violations.

The search framework (SA, Metropolis, time-based cooling, delta evaluation) never changed. All changes added moves, guided move choices, or changed threading, parameters and I/O.

**(c) Working pattern.** The agent first inspected i24 (443 patients, 306 mandatory, 28 days) and the validator's cost functions, and compared weights across instances (min 0–1.1). It then wrote the whole solver in one go (min 2.4). It used Python one-off analyses:
- listing the unscheduled mandatory patients (4.2);
- comparing capacity with demand (5.8);
- a per-surgeon lower bound of 81 unscheduled optional patients (5.9). Its 600 s solution later reached this bound; the agent notes the bound ignores release days.

Testing was almost only on i24, with 4 threads, every result checked by the official validator. Most tests were single 30 s runs with seed 1, i.e. one seed per variant. Other runs:
- 60 s runs with seed 5 for tuning, and a 60 s A/B with seeds 6 and 7 run in parallel (the seed 7 pair was killed by the 2-minute command timeout);
- 100 s for the CYC test;
- 120 s checks (seeds 2, 3) and two 600 s runs (v06 seed 42: 34476; v08 seed 7: 34138);
- one robustness check on 7 other instances at 15 s (min 10.2, all feasible).

The agent decided to keep or drop changes from single-run comparisons. It admitted in its summary that results vary by about ±300, so its tuning evidence is weak. It committed after almost every step (9 commits in 48 min) and stopped at minute 47.9, about 12 minutes before the limit.

**(d) Unusual points.**
- v04 was committed even though its only test was worse than v03 with the same seed.
- In v05–v07 the sync only moves threads to the global best. The final written solution is still the best thread result at the end.
- The reheating option was committed but left disabled.
- The agent noticed that in 30 s runs one thread (thread 0, seed 1) did not place all mandatory patients (cost about 134000 in its log), while the other threads did. It reported this as a risk for unseen instances but did not change the code for it.
- The only uncommitted trials were parameter settings passed through environment variables (T0=10 at min 8.9 and the sweep at min 14.7–20.6). No code edit was reverted.
