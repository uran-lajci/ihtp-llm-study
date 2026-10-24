# Session summary: IHTP solver for i19 (10 committed versions, v01–v10)

**(a) The first version (v01, minute 3.6, 453 lines).** A single-file simulated annealing over patients and nurses together. Construction: patients are shuffled, then stable-sorted so mandatory patients come first and narrower admission windows come earlier. Each patient then goes to the cheapest (day, room) by insertion delta, using the theatre with the cheapest delta for that day. Optional patients are inserted only if their delta is negative. Every room gets a random available nurse in every shift, empty rooms included. The search draws 50% nurse moves and 50% patient moves:
- Nurse moves: change one room-shift nurse, swap the nurses of two rooms in a shift, or put one nurse on a block of 1–6 same-type shifts.
- Patient moves: remove (5%), room (20%), theatre (15%), day ±1–2 (20%), random relocation (15%), room swap with another patient (15%), and either a swap of two patients' days or an unscheduled optional patient taking a scheduled optional patient's slot (10%). Picking an unscheduled patient means trying to insert it.

Acceptance is Metropolis. T falls geometrically from 60 to 0.5 as a function of elapsed time, so it is coded `time_based`. All evaluation is incremental (delta). Room capacity, gender mix, theatre overtime and surgeon overtime are penalised (2000/2000/40 per unit). Admission windows, room compatibility and mandatory admission are never violated, hence `mixed`. Four threads run independently with different seeds, and the best feasible solution is written. The 20 s test on i19 gave 45678 (validated feasible). The solver's own full-recount check showed a mismatch (62457 vs 45757), caused by counting non-working nurse shifts. v02 fixed this.

**(b) Evolution.**
- v02 (9.9): threads synchronise at 20 phase boundaries by copying the best thread's *current* state. T0 lowered to 30 after 60 s single-thread tuning runs. Cost-check bug fixed.
- v03 (14.1): greedy nurse "repair" for continuity of care, applied inside patient moves (REP = 75%). Nurse moves skip empty rooms.
- v04 (20.8): adaptive multiplier on hard violations. Partner for the day swap taken from the same surgeon's patients. Day swap may also exchange rooms. Motivated by i16 being infeasible, which it still was after this version.
- v05 (23.6): HWMAX made a parameter, defaults unchanged.
- v06 (24.7): two new nurse moves: a nurse who already cares for a patient in the room, and a two-room swap over a block of shifts.
- v07 (26.6): the replace-by-unscheduled move may shift the day by up to ±2.
- v08 (27.9): overtime penalty raised from 40 to 200. This made i16 feasible.
- v09 (35.6): room-compatibility matrix (speed). Room-swap partner taken from overlapping patients.
- v10 (47.8): a final first-improvement polish over nurse changes and room changes.

One uncommitted attempt: at 35.7, the day move also changed the room 30% of the time. It looked worse and was reverted at 36.8 (c9).

**(c) Working pattern.** The agent never opened the PDF. It read the validator source and the instance JSON (0.2–0.5 min), compiled the validator, and wrote the whole solver in one step (2.9 min). It checked every result with the official validator. After v01 it analysed the solution: bed use per day, which patients were unscheduled, surgeon slack (3.5–8.5 min). Later it analysed i16's surgeon demand.

Testing used:
- mostly 30–60 s single-thread runs (NT=1), with 4 configurations or seeds run in parallel, 2–4 seeds each, chiefly on i19;
- i16 for feasibility;
- sweeps over all 30 instances at 10 s (min 15.4 and 27.9);
- 4-thread runs of 60, 120, 150 and 600 s.

Parameters were exposed as environment variables (TS, TE, PH, NR, REP, REPALL, SK, HWMIN, HWMAX, WCAP, WMIN) and swept without code edits. Changes were usually committed right after one small batch of runs, often before any comparison with the previous version: v03 was committed before its REPALL test, and v09 and v10 had no before/after comparison. Differences were small next to seed noise, as the agent itself said at the end. The single 600 s run (36.8–46.9 min, on v09) gave 43088 in 581 s. The final commit (v10) got only 20 s, 15 s and 8 s checks.

**(d) Unusual points.**
- The cooperative scheme copies the best *current* state between threads, not the best state found so far.
- Polish runs on each thread's current state, not on its best.
- The agent stopped at 48.3 min, with about 12 minutes left.
- The closing summary says a shift with no available nurse would crash the solver.
- From the code alone it is unclear whether the "repair" step should count as a move or as a nurse re-optimisation. I coded it as `nurse_reoptimize`. I coded the replace-by-unscheduled move as `ejection_chain`.
