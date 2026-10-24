# Session i14: how the solver was developed

**(a) The first version (v01, minute 3.0, 273 lines).** A single-file simulated annealing solver with fully incremental (delta) cost bookkeeping per room-day, room-shift, nurse-shift, OT-day and surgeon-day. Each patient has a day, room and theatre, and each room-shift gets exactly one working nurse.
- **Hard constraints:** admission windows, room compatibility, nurse presence and room coverage hold by construction. Capacity, gender mix, and OT and surgeon overtime are penalised with weight 1000 (coded `mixed`).
- **Construction:** occupants are placed first. Every room-shift gets a random working nurse. Mandatory patients are then inserted in due-date order at their cheapest (day, room, OT). Optional patients start unscheduled.
- **Moves:**
  - 40% single-patient moves: insert, remove, new room, new day, day ±1, new OT, or all three at once.
  - 10% two-patient swaps: room, day+OT, or everything.
  - 25% random nurse change.
  - 13% nurse swap between two rooms in the same shift.
  - 12% one nurse to one room over consecutive same-type shifts.
- **Acceptance and stopping:** Metropolis acceptance. The temperature is T = 30·(0.3/30)^f, where f is the elapsed fraction of the time. The search stops at 97% of the limit minus 1 s.
- **Threads:** 4 independent threads with different seeds; the best feasible result is rechecked from scratch and written. The first 30 s run on i14 scored 10176.

**(b) Evolution.**
- **v02 (8.6 min):**
  - New 5% band: replace a scheduled optional patient by an unscheduled one, or move a whole theatre-day to another theatre (coded `other`).
  - Swap share halved to 5%.
  - Day-wise variant of the nurse block move.
  - Environment overrides for T0, T1 and HW.
  - Tests at 30 s, seed 1: 9929 and 9916, against 10176 for v01. A 15 s feasibility check on 7 other instances passed.
- **v03 (20.1 min):**
  - A 5% "best nurse for one room-shift" move.
  - Temperatures changed to 50→0.1, chosen by a 60 s sweep that compared average thread-best costs.
- **v04 (24.0 min):** cooperative threads. At every tenth of the run each thread posts its best to a global best under a mutex and restarts from it if its current solution is worse.
- **v05 (30.1 min):**
  - Sharing turned off again. In a 100 s run, all threads converged to about 9852, while independent threads had a best of 9652.
  - A best-placement patient move was added but left disabled (share 0).
  - The replace move is restricted to the same surgeon.
- **v06 (41.1 min):** 64-bit stamp counter for continuity of care, plus guards for patients with an empty day window or no compatible room. Only 10 s feasibility checks.
- **v07 (41.3 min):** only adds a `.gitignore`. A 600 s run with seed 2 scored 9480 (validator: 0 violations). Earlier, a 600 s run of v05 with seed 1 scored 9496.

**(c) Working pattern.**
- **Analysis:** the agent read the instance JSON and the validator source; the log shows no reading of the problem PDF. It wrote the whole solver in about 2 minutes.
- **Capacity checks:** it then ran small Python checks: bed capacity against demand (6.0 min), and surgeon time against surgery demand (10.7 min). These showed that at least 7+4 optional patients must stay unscheduled.
- **Testing:**
  - Almost entirely on i14, with 4 threads.
  - Runs of 20–120 s, mostly 30–60 s, often in the background to avoid the 2-minute tool timeout.
  - Usually 1–2 seeds per setting.
  - Settings were switched through environment variables rather than code edits.
  - The comparison metric was either the best thread or the awk average of the four thread bests.
- **Other instances:** used only for short feasibility checks (7 instances at 6.9 min; i03 at 41 min).
- **Decisions:** taken from single noisy comparisons. Losing settings were left as non-default options instead of being reverted (PBEST, SYNC, PBP, HW).
- **Final checks:** after minute 30 the agent mostly waited on two 600 s confirmation runs. It stopped at 51.3 min with about 9 minutes left.

**(d) Unusual points.**
- **v04 sync decision:** sharing was adopted using the average of per-thread bests. With sharing, that average converges towards the shared best. The agent reversed the decision when it compared the best thread at 100 s.
- **Disabled code:** the best-placement move (v05) is dead code by default. It was tested once (c6), and the agent never commented on it.
- **Bundled commits:** several changes per commit (v02, v05) and no attempts reverted with git. All rejected options stayed in the code as environment switches.
- **Stated reasons:** the reason for the 64-bit stamp fix is not given in the log; overflow of the int counter over long runs is plausible but is not stated.
- **Best-nurse move coding:** the best-nurse move is coded as `nurse_change` (greedy over one room-shift), not as `nurse_reoptimize`.
