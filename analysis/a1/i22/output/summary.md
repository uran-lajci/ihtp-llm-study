# Session i22: how the solver was developed

**(a) The first version (v01, minute 6.5, 401 lines).** One `main.cpp` running simulated annealing in 4 threads. Each thread starts from an "empty" state: only the occupants are placed, no patient is scheduled, and every room-shift gets a random nurse who works that shift. Every room is always covered, so the uncovered-room violation cannot happen. There is no construction heuristic: patients get scheduled by the search's insert moves.
- **Hard constraints:** penalised. Each unscheduled mandatory patient costs 20000; capacity, gender, OT overtime and surgeon overtime cost 1000 per unit. Admission windows, room compatibility and nurse presence are never broken by the moves, so the code is `mixed`.
- **Evaluation:** costs are kept up to date incrementally (delta) through insert/remove/setNurse.
- **Moves:**
  - 50% single-patient moves: insert, remove, change room, change OT, change day, or full relocate.
  - 10% two-patient swaps: rooms, or the whole day/room/OT assignment, or an optional patient replaced by an unscheduled one.
  - 40% nurse moves on an occupied room-shift: change the nurse, swap nurses between two rooms, or put one nurse on a block of up to ±8 days.
- **Acceptance and cooling:** Metropolis. The temperature goes from 30 to 0.3, exponentially in the elapsed fraction of the time.
- **Stopping and output:** the search stops at 0.98·limit − 1 s. The threads share only a locked global best, which is written once at the end (`independent`).

**(b) Evolution.**
- **v02 (12.7 min):** adds smartPlace (15%), which places a patient only where no violation arises, and an ejection insertion (7%). Temperatures become 200→0.5, settable via env TS/TE.
  - The ejection insertion was extended after a run with start temperature 30 ended with mandatory patients unscheduled. It can now also eject patients from a full surgeon-day or OT-day, and it targets unscheduled mandatory patients.
  - 60 s results went from about 51.5k to about 48.3k.
- **v03 (16.9 min):**
  - adds a patient-centric nurse move;
  - draws the swap partner from the same surgeon half the time;
  - makes threads cooperative: at 40/60/80/90% of the run, a thread worse than the shared best reloads it.
  - A 600 s run of v03 gave 46013.
- **v04 (32.7 min):** adds a close-OT move (2%) and the MVR parameter for the nurse-move share (default unchanged). The agent later said neither "measurably" helped.
- **v05 (37.0 min):** adds a nurse block-swap move, which exchanges two nurses' rooms over up to ±5 days. On 4 seeds it went from 48455–49000 to 47686–48301. The final 600 s run (seed 3) gave 46026 with 0 violations (minute 49.4).

The method codes stay the same throughout (SA, Metropolis, time-based cooling, delta evaluation). Only the moves change, plus the restart-from-best and cooperative threading added in v03.

**(c) Working pattern.**
- **Analysis (minutes 3–5):** read the validator's cost functions, then used Python one-liners to look at i22's size, mandatory count, nurses per shift and bed demand versus capacity.
- **Analysing solutions:** looked at validator cost breakdowns, at bed occupancy per day and at the unscheduled patients (minute 8.9). It also computed a surgeon-capacity bound in Python (minute 15.5: at least 54 optional patients cannot be scheduled).
- **Making changes:** edited the file with Python string replacement, using `assert old in s`.
- **Testing:** almost always 60 s, single-thread (NTH=1) runs on i22, launched 4 in parallel.
  - At first it ran a temperature grid with seed 1. From minute 13 it used seeds 1–4 and compared the sets by eye.
  - Other checks: one 20 s run, one 60 s 4-thread run (v03), and 25 s runs on 8 other instances for feasibility only.
  - Two 600 s 4-thread runs on i22 (v03 seed 7, v05 seed 3), each checked with the validator.
- **Deciding what to keep:** everything that was coded was committed. Parameter alternatives were tried through env variables and dropped when worse: MVR 80/130/160 (minute 29.4), MVR=130 and TS=400 (minutes 37.2–38.3). No code edit was reverted.
- The agent stopped working at minute 50.4, with about 10 minutes left.

**(d) Unusual points and uncertainties.**
- **Untested setting:** the committed temperature 200/0.5 (v02) was never tested as such; the grid only covered 10–300 and 0.3–3.
- **Agent summary vs. log:** the closing summary says an infeasibility happened "on another instance". The log shows it on i22 with start temperature 30 (v01 at TS=10, and the v02 draft at TS=30).
- **Writing the solution:** it is written only once, after the threads join. A crash or kill before then would leave no file. If no feasible solution is found, all patients are written as unscheduled.
- **Unknown judgement for v03:** the bundled changes in v03 were never compared with a same-setting v02 baseline, so the agent's judgement of them is coded `unknown`.
- **Noisy results:** seed noise (±500, as the agent itself noted) is about as large as most of the differences it acted on.
