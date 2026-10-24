# Session i04: how the solver was developed

**(a) First version (v01, min 3.2, 450 lines).** The agent wrote the whole solver in about 1.5 minutes (min 1.8 to 3.2) and committed it after one test. It is simulated annealing over the full decision space: admission day, room and theatre of each patient, plus the nurse of every room and shift. Construction: each room-shift gets a random working nurse, with a 50% chance of copying the previous day's nurse for the same shift. Patients are then shuffled, stably sorted mandatory-first and by narrowest window, and each is inserted at the cheapest (day, room, theatre). Optional patients are inserted only if that lowers the cost. Moves: 40% patient moves and 60% nurse moves.
- Patient moves: change day, room or theatre, shift the day by ±1, or change all three; insert or remove an optional patient; swap the rooms or the full assignments of two patients; exchange a scheduled and an unscheduled optional patient.
- Nurse moves: change one nurse, swap the nurses of two rooms in one shift, or give one nurse a random block of 2-13 shifts.

Evaluation is fully incremental, and a rejected move is undone by reversing it. Some hard constraints are penalised at 2000 per unit: capacity, gender mix, theatre overtime and surgeon overtime. Others can never be broken by a move: the admission window, room compatibility and mandatory admission. Only fully feasible states are recorded as best. Acceptance is Metropolis. The temperature goes from 30 to 0.3 as T0·(T1/T0)^(elapsed fraction), over 3 cycles. Each cycle reheats and restarts from the thread's own best. Four threads run independently (different seeds) and post to a global best that no thread reads back. First result: 1956 on i04 in a 20 s run, which the validator confirmed.

**(b) Evolution.**
- **v02 (min 14.9):** two new nurse moves: one nurse for a patient's whole stay, and a block swap between two rooms. The old block move got longer and was used less. Also added env-var hooks (T0, T1, NC, PM, HW, SHARE, PH2) for experiments. Their defaults left the behaviour unchanged.
- **v03 (min 25.0):** new defaults T0=20, T1=0.2 and one cycle. In practice this removed the restarts. Also added an INIT solution loader and a FRESH-restart hook (both off by default).
- **v04 (min 30.0):** a same-surgeon day swap and a "random day, best room" move, plus a tighter stop margin (594 s of a 600 s limit). These moves were motivated by i28 being infeasible.
- **v05 (min 33.5):** per-thread temperature multipliers (1, 0.5, 2, 1), which makes the threads a portfolio. If nothing feasible is found, the solver now writes the lowest-cost infeasible state as a fallback.
- **v06 (min 35.7):** input guards only: due days are clipped, and a patient with no compatible room gets all rooms.

**(c) Working pattern.**
- **Analysis first:** a Python summary of i04 and of all 30 instances (sizes, weights), and a scan of the validator's code (min 0.2-1.0). Later: an analysis of i04 usage, release vs admission days and surgeon and theatre capacity (min 14.9), nurse-shift counts (min 20.5), and surgeon capacity vs mandatory demand on i28 (min 28.5).
- **Tuning through env vars:** almost all tuning happened without editing the code between runs. Most tests were 20 s on i04 with 4 threads, reading each thread's best. Some runs used 60 s, one 90 s, one 300 s (min 15.1-20.2) and one final 600 s (min 33.5-43.7, result 1898). Seeds were fixed (1, 3, 5, 7, 11, 42) or `$RANDOM`.
- **Kept or dropped:** the agent dropped options that showed no clear gain over these noisy 4-value samples: PM, HW, SHARE, PH2, FRESH, and nurse-only re-optimisation from INIT (1916 to 1914). The code for them stayed in, switched off.
- **Other instances:** two broader checks with 8 s runs on all 30 instances (min 25.0 and min 30.0, the second with the v04 binary). They found i28 infeasible; v04 fixed it in a 30 s test (78070).
- **Later commits:** v05 and v06 were committed with only feasibility checks. The 600 s run used v05.

**(d) Unusual points.**
- **Uncommitted experiment code:** several experiments were committed as dormant code (SHARE, PH2, FRESH, CL, INIT, PM, HW). The coded method describes only the default path.
- **T0=20 untested:** the default T0=20 chosen in v03 was never itself tested in a sweep. The 20 s sweeps favoured T0=10, and the only run at T0=20 was the FRESH test.
- **Untested move changes:** the new nurse moves in v02 were kept without a comparison. Their only two 20 s runs (1929-2051) look no better than earlier runs without them.
- **Final run vs final commit:** the final 600 s run was on v05, not on the final commit v06. The agent stopped at min 44 with time left. It reported that it had not re-run i28 for 600 s or the other instances on the final commit.
- **Cost profile:** on i04, patient delay (about 900-975) dominates the cost. The agent attributed this to surgeon availability.
