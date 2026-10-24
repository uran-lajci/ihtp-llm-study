# Session i01: how the solver was developed (8 commits, 3.2–49.2 min)

**(a) First version (v01, 3.2 min, 349 lines).** A single-file simulated annealing solver. Patient placement and nurse assignment are kept in one state, and every move cost is computed incrementally (delta). Some hard constraints are never broken: admission windows, room compatibility, mandatory patients, and room coverage, because every room-shift gets a nurse who works that shift. Gender mixing, room capacity and theatre or surgeon overtime are allowed but penalised (5000 per unit, 300 per minute). Only feasible states are saved as best. **Construction:** each room-shift gets a random working nurse. Patients are then inserted greedily at the cheapest day/room/theatre: mandatory patients first, then by window width, with ties in shuffled order. An optional patient is inserted only if that lowers the cost. **Moves:**
- 35% single-patient moves: unschedule (1 in 10), or change day, room, theatre or all three, or insert an unscheduled patient.
- 10% swap the rooms of two patients.
- 25% change the nurse of one room-shift.
- 18% give one nurse 1–12 consecutive shifts of a room.
- 12% swap the nurses of two rooms.

**Acceptance and threads:** Metropolis acceptance, with temperature T0·(T1/T0)^(elapsed fraction) and T1 = 0.3. Four threads use T0 = 60 or 30 by thread parity (coded `portfolio`); the best of the four is written at the end. The run stops min(5 s, 5%) before the time limit.

**(b) Evolution.**
- **v02 (8.8 min):** adds a full swap of the assignments of two patients, where one may be unscheduled, and a ±1-day shift. The temperatures can be set through env vars. The committed defaults (50/0.3) are not the 500/0.5 the agent had tested with.
- **v03 (17.2):** splits the run into segments of max(15 s, tl/4). After each segment, threads restart from the global best shared through a mutex, with a reheat to 0.1·T0. Defaults become T0 = 500 and T1 = 0.5. This is a cooperative design.
- **v04 (25.6):** adds a patient-centric nurse move (one nurse for the patient's whole stay) and a nurse-only SA polish on the global best in the last 2% of the time. Adds env overrides for the penalties.
- **v05 (28.7):** patient moves go from 45% to 75% of all moves.
- **v06 (34.4):** the default segment is the whole time limit, so each thread runs one long anneal. The restart code stays but is no longer reached; threads share only for the final polish.
- **v07 (38.5):** T1 = 0.15.
- **v08 (49.2):** a guard that skips patients with an empty window or no compatible room.

From v01 onwards the method stays SA with delta evaluation. Penalties are mixed, and there is no exact component or decomposition.

**(c) Working pattern.**
- **Analysis (0.5–1.6 min, 7.6 min):** the agent read the instance JSON and the validator source, and compared sizes and weights across instances. At 7.6 min it checked i01's capacity: all 28 patients are optional, and the surgeon has 4080 minutes against 6300 requested.
- **Testing:** the agent never wrote a test script. It tuned through env variables (T0, T1, SEG, REH, HW, HWM, PF, PT, PS), so many experiments needed no code edit. Most comparisons are 20 s runs with 4 threads and one seed. The agent read the four per-worker costs as a sample, mostly on i01, often also i10 and i30. Some decisions used single 60 s runs (seeds 2 or 4), and there was one 120 s run.
- **Validation:** feasibility was checked with the official validator before most commits, using short 10–30 s runs.
- **Keeping changes:** it kept a change when the per-worker costs looked lower, and dropped one attempt (theatre preference, 28.7–29.8) with `git checkout`.
- **Full-length run:** a single 600 s run of v07 (seed 7, 38.2–48.7 min) gave 3885, feasible. The agent noted this was worse than its 60 s results (3853–3868).
- **End:** the session closed at 49.3 min, about 11 minutes early.

**(d) Unusual points.**
- **v02 defaults:** v02 was committed with defaults (T0 = 50) that differ from the settings used in its own tests.
- **Untested final commit:** the final version, v08, was committed after only a 10 s check. The 600 s run had used the v07 binary.
- **Polish kept:** the nurse-only polish was kept at 2% even though the agent's own tests, and its closing summary, say it gained nothing.
- **Reheat abandoned:** the restart-from-best and reheat machinery added in v03 is effectively switched off from v06 on.
- **Weak comparisons:** many comparisons rest on a single seed and differ by less than the spread between workers (about 3850–3950 on i01). The agent itself noted this spread.
- **Stale threading claim:** the closing summary says the four threads run "independent searches". That is true of the main anneal from v06, but they share the global best for the polish.
