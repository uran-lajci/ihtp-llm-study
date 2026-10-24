# Session i03: how the solver developed

**(a) First version (v01, minute 2.9, 205 lines).** One file, written in a single step at about 2.4 min after a short look at the instance and the validator's cost names. It is a simulated annealing over the whole problem at once: patients' day, room and theatre plus the nurse for every room-shift. Cost changes are computed incrementally inside `toggle`/`setNurse` (delta evaluation).
- **Construction:** randomized greedy. Patients are shuffled, then sorted with mandatory patients first and narrow windows first. Each one goes to its cheapest (day, room, theatre) if that lowers the cost. Nurses are drawn at random for every room-shift.
- **Hard constraints:** mixed handling. Capacity, gender mix and unscheduled mandatory patients cost 2000 each; theatre and surgeon overtime cost 30 per minute. Room compatibility and admission windows are enforced by how moves are built.
- **Moves:** 45% nurse moves (change one nurse, or swap the nurses of two rooms in a shift). 40% patient moves: remove an optional patient, random relocate/insert, room only, theatre only, or day ±1–2. 15% swap of two scheduled patients.
- **Acceptance and cooling:** Metropolis, with T = 60·(0.3/60)^(elapsed fraction).
- **Threads:** 4 independent threads with different seeds. They only share the best feasible solution, which is written every 5 s.

**(b) Evolution.**
- **v02 (7.7):** adds a move that inserts an unscheduled patient and removes a scheduled optional one, preferably of the same surgeon. This came after the agent found the surgeon's capacity (3480 of the 7860 minutes requested) limits how many patients can be admitted (4.0–5.4 min).
- **v03 (9.1):** adds a nurse block move: one nurse covers a room for 1–6 days of consecutive shifts.
- **v04 (11.8):** an adaptive multiplier (0.1–3) on the hard penalties, plus environment overrides for testing (threads, T0, T1).
- **v05 (19.6):** T0 raised from 60 to 150. Move shares can be set by environment variables; the defaults stay the same.
- **v06 (24.2):** half of the swap partners come from the same surgeon, with three swap modes. Half of the nurse candidates are nurses already caring for a patient in the room.
- **v07 (27.6):** threads become cooperative. At 50/75/90% of the run each thread takes the global best if it is better than its own solution.
- **v08 (40.0):** for small instances (nc = min(8, 400/P) cycles; 8 for i03) there are nc−1 short SA runs (the first from the initial solution, the others from new greedy solutions), then a final polish from the global best with T0×0.2. Relocation also prefers early days 30% of the time. The final run of v08 gave 10505 (600 s, seed 7), against 10540 for v07 (600 s, seed 42).

**(c) Working pattern.**
- **Analysis:** the agent printed the instance sizes and weights of i01/03/10/20/30 (1.5 min), then the patient table and capacity sums of i03 (4.0 min). It checked how many patients the surgeon's time can hold (5.4 min) and read the validator's cost breakdown after most runs.
- **Early tests:** two 30 s runs on i03 with 4 threads, seeds 1–2.
- **From 10.4 min:** a script `/tmp/bench.sh` runs 4 seeds (11–14) in parallel, 1 thread each, 30 s (once 120 s). The agent compared the printed costs by eye; no averages or statistics were computed.
- **Parameters:** tuned through environment variables (T0, T1, PN/PP/PU) without editing the code. Untested values were dropped silently. Rows c4 and c5 in `changes.csv` are these trials, coded as attempts.
- **Other instances:** robustness checked with 60 s single-thread runs on i30/i15/i25/i08 and 15 s runs on i10/i01. All were feasible.
- **Long runs:** two 600 s runs (v07 at 27.7 min, v08 at 40.0 min). The agent spent about 10 min of each mostly waiting in `sleep` commands. The comparison that led to v08 rests on one run per version.
- **What it kept:** every committed change was kept, and no commit was reverted. The decision rule seems to be "lower than the previous few numbers". v07 was committed with no same-length baseline.

**(d) Unusual points.**
- **No reasoning in the log:** the log has no reasoning text apart from the final summary. Reasons for most changes are therefore unknown or inferred from the analysis commands that came just before.
- **v04's evidence is mixed:** the adaptive penalty was committed after a 4-seed comparison in which one adaptive run was clearly worse (11186), so the case for keeping it is not clear-cut.
- **Untested change inside v08:** the early-day bias in v08 was first built as a separate binary and tested on only 2 seeds with no baseline. It stayed in the working file and was committed together with the restart cycles, with no separate verdict.
- **Testing knobs left in the code:** the final solver still reads several environment variables for testing (`IHTP_THREADS`, `T0`, `T1`, `PN`, `PP`, `PU`, `NC`).
- **Early stop:** the session ended at 50 min, about 10 min before the limit.
