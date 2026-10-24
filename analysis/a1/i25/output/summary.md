# Session i25: how the solver was developed

**(a) First version (v01, minute 3.2, 473 lines).** One C++ file. It is a simulated-annealing solver with incremental (delta) cost tracking for every constraint and cost, kept as per-room-day, room-shift, nurse-shift, surgeon-day and theatre-day counters. Hard constraints are handled in two ways:
- **Penalised** (weight 2000 per unit): room capacity, gender mix, surgeon and theatre overtime, and unscheduled mandatory patients.
- **Never broken, by the way moves are built:** room compatibility, admission windows and nurse presence.

*Construction* is randomized greedy. Patients are shuffled, then mandatory patients go first, ordered by due day. Each patient gets its cheapest (day, room, theatre) by trial insertion, with random noise of 0–2 added to the cost. Optional patients are inserted only if that lowers the cost, and nurses are assigned at random. Construction is capped at 30% of the time.

*Moves*:
- 45% single-patient moves: insert, remove, day, room, theatre, or day+room.
- 10% swap of rooms or days (with theatres) between two patients.
- 5% swap of a scheduled optional patient with an unscheduled one.
- 40% nurse moves: change, swap between rooms, or one nurse over a block of 1–8 shifts.

*Acceptance* is Metropolis, with T = 30·(0.5/30)^(elapsed fraction). *Threading:* 4 independent threads. They only offer feasible improvements to a mutex-protected global best, which is written at about tl−1−0.002·tl seconds.

**(b) Evolution.**
- **v02 (12.2):** hard weight 200 and T 15→0.3, both from parameter sweeps. Adds smartOT (prefer a theatre the surgeon already uses, or one already open) and a room-overcapacity ejection. Writes an infeasible fallback when nothing feasible was found.
- **v03 (15.8):** prompted by i20 being infeasible. Adds an adaptive hard weight (raised while infeasible, lowered back to 200 once feasible) and a surgeon-overtime ejection. Construction now orders mandatory patients by window slack.
- **v04 (18.1):** prompted by i28. Adds pickDay (a day where the surgeon still has time). While infeasible, half of the patient moves target patients involved in violations.
- **v05 (19.5):** threads become cooperative. At 40%, 70% and 90% of the time each thread adopts the global best if it is better than its own.
- **v06 (24.6):** T0/T1 changed to 10/0.15 after a sweep. A nurse change can copy the nurse from the adjacent day's same shift.
- **v07 (29.4):**
  - pickRoom (free beds, no opposite gender) for room changes and insertions.
  - A same-surgeon day/theatre swap.
  - Mandatory patients may be unscheduled while infeasible, and are reinserted with ejections.
  - A segfault fix (theatre −1, found with AddressSanitizer).
  - v07 is the final commit. Its 600 s 4-thread run on i25 gave 11166, validated.

The framework never changed: one-phase SA, no exact parts, no decomposition.

**(c) Working pattern.**
- **Analysis.** The agent read the instance JSON and the validator's cost functions (0.7 min). It never opened the PDF in the log. At 11.9 min it computed capacity totals for i25 in Python: beds 1232 vs. demand ~1162, theatre 53280 vs. surgery 36000, surgeon time 39600.
- **Testing tools.** It wrote the full solver in one go. It added environment-variable overrides (T0, T1, HW, NTH) to sweep parameters without editing code. Every test result was checked with the official validator.
- **Typical runs:**
  - 60–90 s single-thread runs on i25, 4 in parallel, either over 4 parameter settings with one seed, or over seeds 1–4 or 3–6.
  - 10 s single-thread runs on a few hard instances (i20, i28, i18, i22, …).
  - One 10 s sweep over all 30 instances (16.9 min).
  - Few full 4-thread runs: 30 s, 150 s and 60 s on i25, plus the final 600 s.
- **What drove the work.** Choices on i25 were made from single runs, with differences often smaller than the noise. The agent itself put the noise at about ±60. Most work after minute 13 went into feasibility on i20/i28, not into i25 cost. Changes were kept as soon as one run looked equal or better; v05 (sync) was committed after one run with no baseline.
- **No discarded attempts.** Every code edit seen in the log ended up in a commit: there are no reverts, `git checkout` or dropped edits. So `changes.csv` has only commit rows. The rejected parameter settings in the env-var sweeps were tests, not code changes, and are reported as evidence under c1 and c5.

**(d) Unusual points.**
- **Session ended early.** The agent stopped at 40.2 min with about 20 minutes left. Of that, 29.4–39.5 min was spent waiting for the 600 s run.
- **i28 left unresolved.** i28 was still infeasible (1 unscheduled mandatory patient) in the last test, and the agent says so in its closing summary. That summary says "with 4 threads it got one in 15 s", but the run in the log used 2 threads under AddressSanitizer and still had 1 violation.
- **Loss of diversity.** In the final 600 s run all four threads ended at 11166–11167, which suggests the best-solution sync removed diversity between threads. The agent did not comment on this.
- **Commit messages miss content.** For example, v02's message does not mention the HW change or the infeasible-output fallback, and v07's mentions neither pickRoom nor the bug fix.
