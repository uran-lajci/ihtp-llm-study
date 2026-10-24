# Session i27: how the solver was developed

**(a) First version (v01, committed at 3.0 min, 350 lines).** A single-file simulated annealing solver that searches patients (day, room, theatre) and the nurse of every room-shift together in one state.
- **Evaluation:** costs are updated incrementally by `place`/`setNurse`.
- **Hard constraints:** capacity, gender mix, OT and surgeon overtime, and unscheduled mandatory patients are penalised with a weight of 1000. Room compatibility and admission windows are kept because the moves only pick valid rooms and days. Every room-shift always has a nurse, so rooms are never uncovered.
- **Construction:** a random working nurse for every room-shift, then greedy best insertion of patients. Mandatory patients go first, then those with the narrowest window. Optional patients are inserted only if that lowers the cost.
- **Moves:** 45% patient moves: insert, remove, change day/room/OT, or swap two patients' rooms or their day+room+OT. 55% nurse moves: change, swap between rooms, or a block of 2–7 shifts.
- **Acceptance and cooling:** Metropolis acceptance. The temperature is T0·(T1/T0)^(elapsed fraction), with T0=100 and T1=1. The search stops at 0.97·limit − 1 s.
- **Threading:** 4 independent threads; the best one is written at the end.

**(b) Evolution.**
- **v02 (7.0 min):** adds an ejection/replace move: an unscheduled patient takes the slot of a same-surgeon patient, who is relocated or dropped. The swap partner is biased to the same surgeon. Moves the patient-move share PM and the thread count NT into environment parameters.
- **v03 (13.9 min):** the replace partner can also come from a bed (room-day). Adds sharing of the best solution between threads from 30% of the run, every 10% of the time: a thread publishes its best, or with probability ½ reloads the global best. PM=75.
- **v04 (18.8 min):** adds a patient-centric nurse continuity move (25% of nurse moves) and sets T1=0.3.
- **v05 (22.3 min):** adds an OT-closing move (≈0.5% of iterations) and sets PM=65.
- **v06 (27.5 min):** the hard-violation weight is set per thread (150 for three threads, 1000 for thread 3). Only feasible solutions are saved as the best.
- **v07 (30.4 min):** adds `.gitignore` only; the code is identical to v06.

Results on i27, 4 threads, as seen by the agent:

| Version | Run | Cost |
|---|---|---|
| v01 | 30 s | 55773 |
| v03 | 90 s | 52833 |
| v04 | 90 s | 52525 |
| v05 | 90 s | 52460 |
| v06 | 90 s | 51878 |
| v07 (same code as v06) | 600 s, seed 42 | 50098, feasible |

**(c) Working pattern.**
- **Analysis:** it read the validator's cost functions (0.2–0.9 min) and checked bed capacity against demand (2156 vs 2290 bed-days). After the first runs it looked at which patients stayed unscheduled per surgeon (4.3 and 5.7 min) and at the validator cost breakdowns. These analyses drove the replace move (surgeon time is the bottleneck) and the continuity move.
- **Testing:** almost all tests were on i27 only. Parameter sweeps (T0, T1, PM, HW) ran as 4 parallel single-thread processes (NT=1) of 60, 90 or 180 s. They usually used one seed per setting, sometimes two or three. Each candidate version got one 4-thread 90 s run with seed 1, checked with the validator. It also ran 10 s feasibility checks on 7 other instances after v03 and after v06.
- **Decisions:** it kept a change when its single 90 s result beat the previous version's. Parameter defaults came from the best sweep value: PM 75, then 65; T1 0.3; HW 150. In its closing summary it says seed noise was about ±500, so the settings "are not firmly established".

**(d) Unusual points.**
- The agent stopped developing at about 30 min out of 60. It spent the rest waiting for a 600 s validation run and finished at 40.6 min.
- There are no uncommitted code attempts in the log. It did run parameter sweeps that it then dropped. The last sweep (28.6 min, 90 s, seed 7) gave T0=200 → 52721 against T0=100 → 53499, but the default stayed at 100.
- The HW=60 test on seed 2 found no feasible solution. This is the evidence behind keeping one thread at weight 1000.
- Some changes were bundled without an A/B test: the bed-based replace and the thread sharing (v03), and the OT-closing move (v05, tested together with the PM change).
- In v06, construction always uses weight 1000. A thread whose starting solution is infeasible begins with no best solution until it finds a feasible one.
