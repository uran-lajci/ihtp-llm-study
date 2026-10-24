# Session i02: how the solver was built

**(a) First version (v01, minute 2.9, 423 lines).** One C++ file, written in a single step at minute 2.3 after about 2 minutes reading the instance JSON and the validator source. It is simulated annealing with incremental (delta) cost updates through add/remove/setNurse operations. A full recomputation runs only once at the end, as a check. **Construction:** every room-shift gets a random working nurse, so rooms are never uncovered. Patients are then inserted in random order, mandatory first, each at the cheapest feasible (day, room, theatre); optional patients are inserted only if this lowers the cost. **Moves** (shares 40/10/25/10/15%):
- a patient move: insert an unscheduled patient; remove an optional one (1/20); or change day, room or theatre, shift the day by ±1, or change all three at once;
- a swap of the day and/or room of two patients;
- a change of one room-shift's nurse;
- a nurse swap between two rooms in the same shift;
- a block assigning one nurse to a room for 2-9 of that nurse's working shifts.

**Acceptance and constraints:** Metropolis acceptance, with T = Thi·(0.3/Thi)^(elapsed fraction), i.e. time-based. Every hard constraint is checked before a move, except unscheduled mandatory patients, which cost 100000 (coded `mixed`). **Threads:** 4 threads run independently and the best one is written. Their only difference is the start temperature (Thi = 30+10·tid), so this is coded `portfolio`. The first 10 s test had a cost mismatch in the verification function: excess workload was counted for shifts where the nurse does not work. The agent fixed it with `sed` before the first commit.

**(b) Evolution.**
- **v02 (7.8):** ejection insertion for mandatory patients. It removes blocking patients, optional ones first, until the slot is free. Construction now sorts by admission-window width. The trigger was i20, which had 6 hard violations (unscheduled mandatory patients). Three edits got i20 to 0 violations.
- **v03 (16.0):** with probability REP=20%, a patient move also greedily re-picks the nurse of every shift of the patient's stay. The agent added this after a diagnostic: with nurse weights at zero (ZN), patients alone reached delay 100, but nurse costs exploded (3423). Re-optimising only the nurses (NURSEONLY, INIT) gave 1632. This version also added code for annealing cycles with a shared global best. Its default (CYC=1) is never triggered, so threads stay independent. Env-variable knobs were added too.
- **v04 (19.9):** tuning only: REP 50, THI 40.
- **v05 (25.2):** the default of one cycle per 25 s turns on reheating and global-best sharing. At each cycle end a thread loads the global best if it is better than its own best, or otherwise with probability ½. This makes the threads cooperative.
- **v06 (27.5):** nurse repair is also applied to swap moves.
- **v07 (31.5):** cycles of 12 s. The final 600 s check (minutes 31.5-41.4) gave 1265, feasible. The agent then stopped at minute 41.8, with 18 minutes unused.

**(c) Working pattern.** The agent analysed the problem from instance statistics (i02, i10, i20, i30) and from the validator's cost code. The log shows no access to the PDF description at all. Tests were short:
- At first: single 4-thread runs of 10-30 s on i02, plus robustness checks on i10/i20/i30 (20 s) and later i01/i05/i15/i25 (12 s).
- From minute 16: a script running 4 single-thread seeds (1-4, later also 5-8) for 30 s in parallel. The agent compared the sorted cost lists.
- Longer runs: a 60 s and a 120 s run, and one 600 s run at the end.

Parameters were set through environment variables, so most tuning needed no code edits (THI, TLO, CYC, REP, B1). The agent kept the setting with the lower costs on these few noisy samples. The only true A/B code comparison was v06, using `git stash` against v05: seeds 5-8 gave 1297-1311 vs 1301-1310. That change was committed without comment. There were **no reverted code attempts**: every code edit ended up in a commit, so changes.csv has only commit rows. Diagnostic code (ZN, INIT, NURSEONLY, the full-cost mismatch check) stayed in the solver, switched off by default.

**(d) Unusual points.**
- The v03 commit bundles the cycle/sharing machinery, but it only becomes active in v05.
- The v02 comment says "remove optional patients", yet the code can also eject mandatory patients, ordered after the optional ones.
- In v03, REP was committed at 20 although the 20 s test favoured 60. The 4-seed benchmark later moved it to 50.
- Every benchmark used NT=1. So global-best sharing between threads (v05+) was only tested in single full 4-thread runs (110 s → 1279, 600 s → 1265). By the agent's own note, all threads ended on the same solution.
