# Session i03: how the solver developed

**(a) The first version (v01, min 2.9, 205 lines).** One C++ file for simulated annealing over the whole problem at once: each patient's admission day, room and theatre, plus the nurse for each room and shift. Cost changes are computed incrementally (delta evaluation) through counters per room-day, theatre-day, surgeon-day and nurse-shift.
- **Construction.** Patients are shuffled, then stable-sorted with mandatory patients first and narrowest windows first. Each is inserted at its cheapest day/room/theatre, but only if that lowers the cost. Nurses start as a random available nurse for each room-shift.
- **Hard constraints, kept.** Admission windows, room compatibility, nurse availability and room coverage are never violated.
- **Hard constraints, penalised.** Room capacity, gender mix and unscheduled mandatory patients cost 2000 each. Theatre and surgeon overtime cost 30 per minute.
- **Moves.**
  - Nurse moves, 45% of iterations: change one nurse, or swap the nurses of two rooms.
  - Patient moves, 40%: remove an optional patient, relocate or insert at random, change only the room, only the theatre, or shift the day by ±1 or ±2.
  - Swap two scheduled patients, 15%: days and theatres, and/or rooms.
- **Acceptance.** Metropolis, with T = 60·(0.3/60)^(elapsed fraction).
- **Threads.** 4 independent threads with different seeds. They share only a mutex-protected best feasible solution, which is written every 5 s and at the end. The stopping margin is max(1 s, 1%) + 0.5 s.

**(b) How it evolved.**
- **v02 (min 7.7).** Adds a move that schedules an unscheduled patient and removes a scheduled optional one, preferably one with the same surgeon on that day.
- **v03 (9.1).** Adds the nurse block move: one nurse covers a room for 1–6 days of consecutive shifts.
- **v04 (11.8).** Makes the hard-penalty multiplier adaptive (0.1–3). Adds environment hooks for testing.
- **v05 (19.6).** Raises T0 from 60 to 150, after a sweep over 20, 60, 150 and 400. Move shares become parameters with the same defaults.
- **v06 (24.2).** The swap partner has the same surgeon half the time, and swaps can be rooms only, days only, or both. New nurses are biased towards nurses already caring for the room's patients.
- **v07 (27.6).** Threads jump to the shared best at 50/75/90% of the run if it is cheaper, so the threads now cooperate.
- **v08 (40.0).** Splits the run into min(8, 400/P) cycles, which is 8 for i03. All but the last are fresh greedy+SA restarts. The last phase, twice as long, restarts from the global best at 0.2·T0. Also bundled without mention: an early-day bias in the relocate move, edited at min 27.9.
- **After v08.** No further code changes. The session ended with the agent's summary at min 50.2.

**(c) How the agent worked.**
- **Analysis.** It looked at the instance structure and the validator source, and compiled the validator (min 0.2–0.4). It compared the sizes of i01/i03/i10/i20/i30 (min 1.5). It then analysed capacity: one surgeon with 3480 min against 7860 min of requested surgery, and 214 bed-days needed against 168 available (min 4.0–5.4). It concluded that the unscheduled penalty (7600–8000 of about 10500) is mostly fixed.
- **Testing.** Mostly 30 s runs on i03 only, either 2 seeds with 4 threads, or a script running 4 seeds (11–14) as single-thread processes in parallel. There were a few 60/90/120 s runs and two 600 s runs: v07 seed 42 gave 10540, v08 seed 7 gave 10505. Every result it reports was checked with the official validator.
- **Other instances.** Feasibility checks only: i20, i30, i15, i25 and i08 at 60 s, and i10 and i01 at 15 s.
- **Deciding.** It decided by eye from 2–4 runs, with no statistics. It wrote no reasoning between tool calls (the raw log contains only the closing summary). Every version is committed, and results that were mixed were committed too, for example v04: adaptive 10695/11186/10610/10570 vs fixed 10665/10805/10750/10770. Parameter alternatives (T1=2, two move-share settings) were tested through environment variables and dropped silently.

**(d) Anything unusual.**
- **Hidden change in v08.** The early-day relocate bias was tested once (min 28.2) and then left in the working tree, so it went into v08 under a message that does not mention it.
- **Benchmark script bug.** The script writes to `/tmp/b_$s_$$.json`. Bash reads `$s_` as an empty variable, so the 4 parallel runs share one output file. This is my reading of the script. The printed costs come from stderr, so they are not affected.
- **CPU oversubscription.** Several tests ran on more than 4 cores' worth of threads, which may have affected their results:
  - min 5.6: two 4-thread runs at the same time;
  - min 27.7–28.7: the bias test alongside a 4-thread 600 s run;
  - min 40.1: the i10/i01 checks alongside a 4-thread 600 s run.
- **Waiting.** It mostly waited on the 600 s runs with repeated `sleep` calls, and one test hit the 2-minute tool timeout (min 26.4).
- **Inconsistent claim.** The closing claim that at most 26 patients fit does not match its own min-5.4 computation of 27 by duration alone. That 27 ignores the per-day limits, so whether 26 is correct is not established in the log.
- **Leftover test hooks.** The environment hooks (T0, T1, PN, PP, PU, NC, IHTP_THREADS) remain in the final code with tuned defaults.
- **Ended early.** The session stopped at min 50 with about 10 minutes unused.
