# Session i12: how the solver was developed

**(a) First version (v01, written in a single edit at min 2.7, committed at 3.5, 441 lines).** A single-file simulated annealing over the full solution: each patient's day, room and OT, plus the nurse of every room-shift. Construction: every room-shift gets a random working nurse. Then all patients are inserted greedily at their best-delta (day, room, OT): mandatory patients first, then those with the narrowest window. An optional patient is inserted only if this lowers the cost. Moves:
- 35% single-patient moves: removing a scheduled optional patient (1/10), or a new day, room, OT or all three (this also inserts unscheduled patients);
- 10% swap of two patients (full or room only);
- 55% nurse moves (change 40%, swap between two rooms 30%, the same nurse on a chain of 2–9 consecutive shifts 30%).

Acceptance is Metropolis with T = 60·(0.5/60)^(elapsed fraction). Room compatibility, admission windows and nurse presence are enforced when moves are built. Gender mix, capacity, OT/surgeon overtime and unscheduled mandatory patients are penalised (5000 per unit; 50000 per unscheduled mandatory patient). Costs are updated by delta. A new best is stored only after a full recount finds no hard violations. Four threads run independent seeds and the best is written at the end. The run stops at the limit minus min(5 s, 5%) minus 0.3 s.

**(b) Evolution.**
- v02 (min 10.2): adds the "replace" move: an unscheduled patient takes the slot of a scheduled one, preferring the same surgeon. T0, T1 and the thread count become environment variables.
- v03 (16.9): adds three things:
  - an OT-merge move that moves all of an OT-day's surgeries to another OT;
  - a nurse range swap between two rooms over 2–11 shifts;
  - 4 annealing cycles that restart from the thread's best with a reheat to 0.3·T0.
- v04 (24.0): cycles switched off again (NC=1) and T1 lowered to 0.3. Adds a ±1/±2-day local day move. It also contains PNF/PPF move-share code that defaults to 0 and is never used. Its redirect bounds (48) do not match the actual move ranges (45), which does not matter at 0.
- v05 (26.6): new orchestration. For the first 70% of the time each thread runs repeated fresh SA runs of about 130 s each. Each thread posts its best to a mutex-protected global best. After a barrier, all threads refine the global best at T0=18. Also adds a patient-centric nurse move.
- v06 (38.9): the refinement starts at T0=5 instead of 18, and the multi-start phase is 80% of the time.
- v07 (49.0): README only; the code is identical to v06.

**(c) Working pattern.**
- **Analysis:** read the validator's cost functions (min 0.6) and compared instance sizes (1.5). Computed capacity totals for i12 (3.5) and surgeon capacity against demand (3.6). Profiled a solution's bed and surgeon use and its unscheduled patients (12.3). Estimated a greedy-cover bound on continuity of care (25.2).
- **Testing:** mostly 4 parallel single-thread runs (NT=1) of 50–120 s on i12, varying parameters through environment variables. Sometimes the runs used seeds 1–4 for one setting, sometimes one seed for several settings. Results were checked with the official validator.
- **Other instances:** tested only once, with 20 s runs on i01/i05/i20/i30 (min 26.6).
- **Full-length runs:** two 600 s runs (v05, seed 7: 12363; v06, seed 11: 12380). The 600 s v06 result is slightly worse than v05's, a difference the agent did not discuss.
- **Deciding what to keep:** by eye from single runs, with no statistics. In its summary the agent itself says that run-to-run noise (about ±80) made most tuning inconclusive.
- **Dropped ideas:** move-share redirections (PNF/PPF, min 16.9–20.2) and T1=2 were tried and dropped, but their code stayed in the source.
- **Untested changes:** several changes went in without a direct baseline comparison: T1=0.3 itself, the 80% share, and the patient-centric move (its test results were not discussed).

**(d) Unusual points.**
- The complete delta-evaluated solver was written in under 3 minutes, before any test.
- No explicit repair phase. Feasibility relies on penalties, and only verified-feasible states are stored as best.
- One validator call failed because it ran before the 600 s run had written its file (min 48.3); the agent re-checked after 8 s.
- The raw log contains no readable agent reasoning (the thinking blocks are empty). The `agent_reason` entries are therefore mostly "unknown" or inferred from the analysis steps right before a change, as marked in `changes.csv`.
- The session ended at min 49 with 11 minutes unused.
