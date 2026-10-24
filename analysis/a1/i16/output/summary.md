# i16 session: how the solver was developed

**(a) First version (v01, minute 3.1, 337 lines).** One C++ file. It does simulated annealing over the full solution: day, room and theatre for each patient, plus a nurse for every room and shift. The state keeps incremental cost structures and an undo log (begin/commit/rollback), so every move is delta-evaluated. All hard constraints are penalised with a weight of 1e6.

- **Construction:** for each room and shift, a random available nurse. Then patients are inserted greedily, mandatory first and narrow windows first (random order among ties), each at its cheapest day/room/theatre.
- **Moves (shares out of 100):**
  - 30: joint relocation of day/room/theatre. This also inserts unscheduled patients, and 10% of these moves drop an optional patient.
  - 10: swap the rooms (sometimes the days) of two patients.
  - 35: change the nurse of one room-shift.
  - 13: swap nurses between two rooms.
  - 12: give one nurse a block of 2–9 shifts.
- **Acceptance:** Metropolis. The temperature falls geometrically with elapsed time, from 30 to 0.3.
- **Threads:** 4 independent threads; the best one is written out.

**(b) Evolution.**
- **v02 (4.3):** adaptive hard weight (start 500, raised while infeasible, lowered while feasible). An unscheduled mandatory patient now costs 500 hard units instead of 10, because a 20 s run had left p034 unscheduled. Result: feasible, 12151.
- **v03 (10.7):**
  - "Strict mode": after a thread first becomes feasible, any move that creates a violation is rolled back.
  - The weight now grows more slowly (cap 20000).
  - New same-surgeon day swap / optional-replacement move.
  - 30 s runs: 12657, then 12405, then 11888.
- **v04 (15.9):** an incompatible room or an admission outside the window now counts as a hard violation. The validator had found such violations on i05/i10, and the commit calls it a swap bug. The start temperature changed from 30 to 300 after short TS tests.
- **v05 (22.7):**
  - New ±1-day / optional-replacement move (10%).
  - The run is split into 2–4 SA cycles. After each cycle a mutex-protected global best is updated; even threads restart from it, and later cycles start at Ts/3. So the threads now cooperate.
- **v06 (27.8):** adds an "insert with repair" move. Because of the branch thresholds it can never run: the earlier branch covers `mv<36`, and so does this one. The only effective change is the day move going from 10% to 14%. The agent had seen that the move was slow at 4% and 1% shares (11959, 11655), and called it "effectively switched off".
- **v07 (38.8):** robustness only (due day clamped, age array enlarged).
- **v08 (44.9):** patient moves get double weight (`PEXTRA=40`). In 60/50 s runs this gave 11630/11581, against 11796/11700 without it.

**(c) Working pattern.**
- **Analysis:** the agent read the official validator source (minutes 0.2–0.9) to get the exact semantics. It printed instance statistics with Python: surgeon load versus capacity and bed load (8.6 min), and bed occupancy per day plus the list of unscheduled patients from a solution (12.7 min).
- **Testing:** almost all tests were single runs on i16 with all 4 threads, lasting 15–120 s, with various seeds (1, 3, 5, 7, 8). Every result was checked with the compiled validator. Parameters were exposed through env vars (TS, TF, NOSTRICT, CYC, PEXTRA) and compared with one or two runs each. Other instances (i01, i02, i05, i08, i10, i20, i24, i25, i30) got 20–30 s runs, checked mainly for feasibility.
- **One long run:** a 600 s run of v06 in the background (10914) while it made the v07 edits.
- **What it kept:** a change stayed if the single comparison looked better, or if it at least stayed feasible. The agent itself noted that seed/thread noise (up to about 700) was as large as its comparisons. Its final step was a clean-clone build check.

**(d) Unusual points.**
- The repair move in v06–v08 is dead code, although the commit calls it "rare". The agent's closing summary acknowledges it as effectively off.
- Some comparisons are not like-for-like. v05 was committed after a 60 s seed-5 result (11526/11546) that was worse than the NOSTRICT run of v04 with the same seed (11366). The comparison runs used varying run lengths and seeds.
- The final commit v08 was never run for 600 s; the 10914 figure comes from v06.
- The session ended at about minute 45, before the one-hour limit.
- Hard-constraint handling changes during a run (penalised, then kept feasible), so it is coded as `other` from v03 onwards.
