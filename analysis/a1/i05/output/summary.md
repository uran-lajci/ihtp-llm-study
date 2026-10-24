# Session i05: how the solver developed

**(a) First version (v01, min 6.9, 347 lines).** A single-file simulated-annealing solver that searches patients and nurses jointly and evaluates every move incrementally. Room-day counts, nurse loads, per-patient nurse counts, OT and surgeon loads are kept up to date, and moves are undone through an op log. The agent's totals matched the validator exactly.
- **Construction:** patients are sorted mandatory first, then by narrowest admission window. Each goes to the cheapest (day, room, theatre) by delta, and optional patients only if that lowers the cost. Nurses start random per room-shift.
- **Moves:** 35% single-patient moves (insert if unscheduled; otherwise remove, or change day, room, theatre or all three), 7% room swap of two patients, 5% day+theatre swap, 23% nurse change, 18% nurse block (one nurse on 1–7 consecutive same-type shifts of a room), 12% nurse swap between two rooms.
- **Acceptance and cooling:** Metropolis, with T = 60·(0.3/60)^(elapsed fraction).
- **Hard constraints:** room compatibility, admission windows and nurse presence are enforced by how moves are generated. Capacity, gender mix, overtime, uncovered rooms and unscheduled mandatory patients carry a penalty of 5000 per unit.
- **Threads and time:** 4 independent threads; the best result is written at min(0.97·TL, TL−1.5).
- A day-swap bug (wrong room) was caught by the validator (1 PatientRoomCompatibility violation, min 6.3) and fixed before the first commit.
- **Unusual:** the best solution was only stored while cost < 5000. On i05 (cost about 13000) this never held, so v01/v02 returned the final current solution: the logs show "best = cur" in every thread.

**(b) Evolution.**
- **v02 (min 8.8):** adds a 5% "replace" move (swap a scheduled optional patient for an unscheduled one). Day changes prefer the theatre the surgeon already uses that day. On a 20 s run with seed 1: 12925 vs 13039.
- **v03 (min 11.3):** adds a separate overtime weight HWT (default still 5000, after a sweep over 5/20/100 that showed no clear winner). The best solution is now stored after an explicit feasibility check, which silently fixes the best-tracking problem. Not compared before/after.
- **v04 (min 16.8):** each thread runs SA rounds of 30 s. Later rounds restart from the global best, shared under a mutex, at T0=20 (reheat). Result: 12899 vs 12920 for independent restarts (one 60 s run each, RL=15).
- **v05 (min 23.3):** adds "slack-day" selection (days where the surgeon still has free time) for day changes and insertions. Result: 12885 (seed 3) and 12946 (seed 1) in 60 s runs. A 600 s run with seed 7 gave 12920 (feasible).
- **After v05:** four attempts were dropped: range nurse swaps, mixed restart strategy STRAT=2, HWT=50, and T0B=8/40. They were reverted with `git checkout` (min 36.6) or were env-var runs only. The session ended at min 40.8, with 19 minutes unused.

**(c) Working pattern.**
- **Analysis:** about 6 minutes of analysis: instance structure via Python, reading the validator's cost functions, and a size table of all 30 instances. It then wrote the whole solver in one go (min 5.7).
- **Bottleneck:** analysis between runs (min 6.9, 11.1, 19.9) showed that the single surgeon's time (5520 of 10290 demanded minutes) is the bottleneck, and that about 33 optional patients cannot be scheduled. These findings motivated the replace move and the slack-day moves (inferred; the agent gives no explicit reason).
- **Testing:** almost all tests were single runs on i05: 20 s (v01–v03) or 60 s with RL=15 (v04+), 4 threads, seeds 1–3, checked with the validator. Parameters were exposed as env vars (T0, T1, HWT, RL, STRAT, T0B) for sweeps without rebuilding.
- **Other instances:** i01, i08, i12, i14, i24 and i30 were run only for feasibility checks (10–30 s).
- **Decisions:** a change was kept if a single run looked better. In its summary the agent says seed noise is about ±100, so it "couldn't show that any tuning made a real difference".

**(d) Unusual points.**
- The cost<5000 best-tracking issue in v01–v02 was never mentioned by the agent.
- v05's acceptance evidence was mixed: its seed 1 result (12946) was worse than v04's 12899.
- The 600 s run (12920) was no better than the best 60 s run (12885).
- Two test commands were cut off by the 2-minute tool timeout (min 15.5, 22.1).
- The final solver keeps a default round length of 30 s, while all its tests used RL=15.
