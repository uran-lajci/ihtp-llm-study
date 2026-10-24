# Session i11: how the solver was developed

**(a) The first solver (v01, minute 3.0, 283 lines).** The agent wrote it in one go at minute 2.3: a single file with simulated annealing over the full solution (admission day, room, theatre per patient, plus one nurse per room-shift). Costs are kept by delta evaluation in `add`/`remove`/`setNurse`. Room gender mix, capacity, surgeon overtime and theatre overtime are penalised with weight 2000. Room compatibility, the admission window and admission of mandatory patients are never violated, so the handling is mixed. Construction is a randomized greedy: mandatory patients first, then those with the narrowest window, with random order among ties. Each patient takes the best of up to 300 random (day, room, theatre) options, and an optional patient is added only if that lowers the cost. Nurses start random. Move shares:
- 45% single patient: day, room, theatre, all three, or unschedule (insert if unscheduled);
- 10% swap rooms, or day and theatre, of two patients;
- 25% change one nurse;
- 20% one nurse over 1–9 consecutive shifts of a room.

Acceptance is Metropolis, with T falling geometrically with elapsed time from 60 to 0.5. Four threads run independently and the best result is written; the solver stops at the time limit minus max(1 s, 3%).

**(b) Evolution.**
- v02 (4.2): adds a move that replaces a scheduled optional patient with an unscheduled one of the same surgeon. The first draft unscheduled mandatory patients (22 violations); this was fixed before the commit.
- v03 (6.3): adds a move that removes 1 optional patient and inserts 2 of the same surgeon; T0/T1 settable through environment variables.
- v04 (10.3): adds a nurse swap between two rooms and an adaptive hard-penalty weight.
- v05 (15.0): nurse blocks along the same shift type across days; the run is split into 4 cycles in which all threads restart from the global best at TR=30 (threads now cooperate).
- v06 (19.5): 3 cycles, the first ending at 85% of the time, TR=20.
- v07 (23.3): T0=200; adaptive penalty only in even threads.
- v08 (24.8): nurse moves prefer nurses already on nearby shifts (aimed at continuity of care).
- v09 (27.4): repeated fresh greedy+SA runs in the first phase (about 45 s each on i11); a ±1-day move.

The method stayed SA throughout and only grew from 283 to 350 lines.

**(c) Working pattern.** The agent first looked at the instance's JSON structure and the validator code (minutes 0.6–0.8) and wrote no notes on the problem. Analysis came mainly between versions, through small Python scripts:
- surgeon capacity vs requested surgery time (2.9, 4.2);
- slack per surgeon and day, and the unscheduled patients (6.0);
- delay and open theatres (27.3).

These concluded that surgeon time limits how many optional patients can be scheduled (49 stay unscheduled). Testing:
- almost always single runs with seed 1 and 4 threads, 20–60 s on i11 (one 120 s run);
- from minute 16, 30–60 s runs on i22 as well, because i11 barely moved (about 26150–26290);
- parameters swept through environment variables (T0, TR, NCYC, F0, ADAPT, W8, RL);
- every result checked with the official validator;
- 15–20 s feasibility checks on i01, i03, i06, i14, i15, i22, i25, i27 and i30.

Decisions rested on single runs, and the agent itself says seed noise was as large as the gains. Several commits were made without a comparison (v03 was slightly worse in its one run; v06 and v07 were committed straight away). At 28.7 it started a 600 s run of v09 on i11: 26095, feasible, finished after 9m42s. It then stopped at minute 39.5, about 20 minutes before the deadline, with no further changes.

**(d) Unusual points.**
- Parameter trials through environment variables leave hooks in the code (T0, TR, NCYC, F0, ADAPT, W8, RL). Defaults apply in the final runs.
- v04 committed ADAPT=1 for all threads although in its last comparison ADAPT=0 scored better (26189 vs 26214, 20 s, single runs).
- The cycle restarts make all threads converge to the same solution (log at 14.8 and 19.1).
- The fixed-length restarts in v09 scale with instance size; this was tested only with RL=10.
- Total improvement on i11 over the session was small: 27270 (v01, 20 s) to 26095 (v09, 600 s).
