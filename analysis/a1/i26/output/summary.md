# Session i26: solver development summary

**(a) First version (v01, 3.1 min, 318 lines).** A single-file simulated annealing solver over the full problem: admission day, room and theatre per patient, plus one nurse per room-shift. No decomposition and no exact parts. Costs are updated incrementally (`place(p,±1)`, `setNurse`). Some hard constraints are never broken by any move: room compatibility, admission window, mandatory admission and nurse coverage. Room capacity/gender and theatre/surgeon overtime are penalised with weight 5000, and only feasible solutions are stored as best. Construction: every room-shift gets a random working nurse, reused from the same shift of the previous day if possible. Occupants are fixed. Mandatory patients, narrowest window first with shuffled ties, go greedily to their cheapest day/room, with a random theatre and random noise. Optional patients start unscheduled. Move mix:
- 40% single-patient move: remove/insert optional, or change day, room, theatre, or all three;
- 10% swap of rooms, or of days+theatres, between two patients;
- 20% nurse change or swap of two rooms on one shift;
- 30% one nurse assigned to a contiguous block of a patient's stay.

Acceptance is Metropolis with T = 30·(0.5/30)^(elapsed fraction). Four independent threads run, and the best result is written. The solver stops min(3 s, 5%) before the limit. The first 30 s run on i26 gave 69378, feasible.

**(b) Evolution.**
- v02 (6.2 min): added a replace move (an unscheduled optional patient takes a scheduled optional patient's slot) and same-surgeon partner choice. Theatres are now chosen by a heuristic. Room and theatre penalties got separate weights, with environment overrides. 30 s: 67256 vs 69378.
- v03 (12.7 min): temperature 100→1 instead of 30→0.5, plus an NT variable. Tested with 30 s and 100 s runs (TS=300 scored best at 65832 vs 66526, but 100 was committed).
- v04 (16.2 min): cooperative threads. At 30/50/65/80/90% of the time, threads post to a shared global best and restart from it. Committed after one 120 s run (66735) with no like-for-like comparison.
- v05 (18.7 min): move shares 25/3/7/25/40, with more nurse moves. 60 s, seed 3: 65850 vs 66682. One other seed favoured an even more nurse-heavy mix (MV=20,23,30,45: 66291 vs 66702), but that mix was not adopted. A 600 s run of v05 gave 64378, feasible (validator). This is the final version.
- Attempts on v05 that were reverted or not adopted:
  - a two-room nurse block swap (18.9 min; worse, reverted at 30.9);
  - temperatures TS=300, 1000, 60;
  - looser penalties;
  - an earlier-admission bias for day changes (35.1 min, reverted at 37.3).

**(c) Working pattern.** The agent first read the instance structure and the validator's cost functions (0.5 min). After v01 it checked capacity: bed demand vs capacity, and surgery demand 65910 vs surgeon capacity 52560 (3.2 min). Later it ran per-surgeon slack and unscheduled-patient analyses of solutions (6.1, 12.5 min). Every result was checked with the official validator. Testing used i26 almost exclusively:
- early: 30 s runs with 4 threads, seed 1;
- later: 60–120 s runs with NT=2, so that two configurations ran in parallel on the same seed (seeds 3, 4, 5, 6);
- other instances: one 8 s sanity sweep over 7 of them (13.6 min);
- one 600 s run of the final version.

Parameters were exposed as environment variables (TS, TE, HWC, HWM, MV, NT), so most tuning ran without code edits. Code experiments were built to /tmp/ihtp2 or edited in place, and dropped with `git checkout`. Decisions mostly rested on one or two seeds. In its closing summary the agent itself said the seed noise (about ±500) was larger than most effects, and that even the kept move-mix change "may be within the noise".

**(d) Unusual points.**
- The agent stopped at 37.8 min of its 60, after its last attempt was reverted. All five commits were made in the first 19 minutes.
- At 8.4 min a foreground 120 s test hit the 2-minute tool timeout and was lost, so the agent switched to nohup background runs.
- v03 committed TS=100 although the only test that included TS=300 favoured 300. A later retest on v05 (seeds 5/6) found TS=300 worse.
- The v04 sync lets a thread restart from a global best that the other threads have not yet updated. Threads reach the time fractions independently, and the temperature is not reset.
- The agent's own summary says the solver keeps compatible rooms, windows and mandatory admission as hard rules. This matches the code.
