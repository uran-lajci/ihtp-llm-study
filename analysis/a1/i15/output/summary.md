# Session i15: how the solver was developed

**(a) First version (v01, minute 6.8, 382 lines).** The first version is a single C++ file running simulated annealing over the whole problem: patients and nurses are searched together. Cost changes are computed incrementally through `insert`/`remove`/`setNurse`, which update the room, theatre, surgeon and nurse-load counters.
- **Construction.** Patients are shuffled, then stably sorted with mandatory patients first, ordered by due day. Each one goes to the cheapest (day, compatible room, theatre) slot; a mandatory patient is always placed. Every room-shift starts with a random nurse working that shift.
- **Moves and their shares.**
  - 40% patient moves: insert an unscheduled patient; remove an optional patient (10% of the time); or change its day, room, theatre, or all three.
  - 15% swap of two patients' rooms, or of their day plus theatre.
  - 30% change of the nurse on one room-shift.
  - 7% swap of nurses between two rooms within one shift.
  - 8% one nurse placed on 2–7 consecutive shifts of a room.
- **Acceptance and cooling.** Metropolis acceptance. Temperature is T = 30·(0.5/30)^(elapsed fraction).
- **Hard constraints.** Room compatibility, admission window and mandatory scheduling are always kept. Capacity, gender mix, theatre/surgeon overtime and uncovered rooms are penalised with a weight H that adapts: start 1000, ×1.1 while infeasible, ×0.95 while feasible, floor 50.
- **Threads and output.** 4 independent threads only report their best feasible solution to a global best. The main thread writes that best every 0.5 s and stops at 0.97·limit − 1 s.
- **First test.** 30 s, 4 threads: 12841, feasible according to the validator.

**(b) Evolution.**
- **v02 (10.7).** Adds a ±1–2-day shift move and raises the H floor to 400. Also adds environment hooks TS/TE/NT for tuning. Temperature tests (60 s, 1 thread) kept 30/0.5. The H floor change came right after a seed-4 outlier of 17180.
- **v03 (17.1).** Adds the `pickOT` theatre choice: prefer the surgeon's theatre that day, then an open theatre with spare capacity. Also adds a fallback that writes an infeasible solution if nothing feasible is found. Over 4 seeds at 60 s the mean was exactly the same as v02 (both sums 51311), and the agent committed it without comment.
- **v04 (19.2).** Nurse moves now work across days ("day-stride"): multi-day nurse swaps between two rooms, and nurse blocks that step by day or by shift in either direction. Adds the ZN diagnostic. 4-seed mean 12786 vs 12828. Feasibility was checked on i01–i12 and i22/24/27/30.
- **v05 (24.8).** Move mix changed to 30/10/30/12/18 after trying four mixes on 2 seeds. Threads now adopt the global best at 1/4, 2/4 and 3/4 of the run, which makes them cooperative (100 s, 2 threads: 12621 vs 12704 without). This is the final version: a 600 s run with seed 42 gave 12342 (minute 37.1).
- **Uncommitted attempts.** Temperature 50/0.3 (180 s, minute 12.7). Swap partner drawn from the same room and day (minute 24.8, worse, reverted by `git checkout`). Temperatures 20/0.5 and 30/1 (minute 25.9).

**(c) Working pattern.** About 5 minutes went into analysis: listing the instance's structure and fields, reading the validator's cost functions and checking `PatientLastPossibleDay`. The whole solver was then written in one go and committed as soon as it validated (minute 6.8). Most tests were 60 s runs on i15 with 1 thread, 4 runs in parallel, using seeds 1–4 or two seeds × two settings. There were a few 100–180 s runs and one 600 s run. The agent compared only the "best" line printed by the solver; the validator was used for feasibility and the cost breakdown. Parameters were exposed as environment variables so they could be tuned without recompiling. The agent kept a change when its numbers looked equal or better. It noticed the seed noise itself (about ±150–200 at 60 s) and wrote that its tuning choices were "only slightly supported by evidence". Development stopped at minute 37.5, 22 minutes before the limit, after the 600 s confirmation run.

**(d) Unusual points.**
- The ZN run (minute 17.6) zeroed the nurse weights to measure the patient-side cost (about 7440), and the next step was the nurse-continuity moves.
- v03 was committed even though its test showed no difference.
- Infeasibility is never repaired explicitly; feasibility depends on the adaptive penalty alone.
- Two commands hit the tool's 2-minute timeout. At minute 12.6 the 180 s runs were killed, and the agent restarted them in the background. At minute 29.5 a `sleep` waiting on the background 600 s run timed out.
- The agent checked the 600 s run along the way: 17057 after about 2 min, 14787 after 4, 12733 after 6, 12353 after 8, and 12342 at the end. Longer runs clearly helped: about 12800 at 60 s, 12500–12640 at 180 s.
- The complete v05 was never compared over several seeds at 60 s. Its only whole-version checks are the 2-thread sync test and the single 600 s run.
