# multi_neighborhood_sa — Zanazzo, Smet, Ceschia, Rosati, Schaerf, Vanden Berghe (2025)

**Publication.** SSRN preprint (July 30, 2025) "submitted to Computers & Operations Research", not peer reviewed. The authors defined the IHTP and organised IHTC-2024, so they did not compete as a team (Sec. 1, p. 2). The paper presents two methods: a monolithic MILP (Sec. 4) and a multi-neighbourhood simulated annealing (Sec. 5). The SA is the main method behind the reported results. No source-code link is given; instances, updated UBs and solutions are at https://ihtc2024.github.io/ihtp (Sec. 6.3, p. 21).

**Representation and constraints (Sec. 5.1, p. 13).** There are two structures: a vector of (day, OT, room) tuples, one per patient (−1 = postponed optional patient), and a room × shift matrix of nurses. Auxiliary structures make delta evaluation essentially O(1), linear only in the length of stay. Four hard constraints are relaxed and penalised with high weights: room capacity, gender mix, OT capacity and surgeon capacity. The rule is that violations caused by *interactions* between assignments may be relaxed. Others are kept as invariants: mandatory patients stay scheduled, admission window, room compatibility, and the OT must have enough availability.

**Construction (Sec. 5.2).** Random. All mandatory patients plus a random number of optional ones are placed on a random day in their window, with a random OT that has enough availability and a random compatible room. Each room-shift gets a random on-duty nurse. There is no separate repair phase: feasibility comes from the penalties during the search.

**Moves (Sec. 5.3, p. 14).**
- MoveAdmission (MA): changes a patient's day. Optional patients can also be inserted or removed. OT and room may change with the day or stay the same.
- SwapPatients (SP): swaps the whole (day, OT, room) tuple of two patients, including a scheduled with an unscheduled patient. Both must be compatible with each other's day and room; lengths of stay may differ.
- ChangeNurse (CN): gives a non-empty room-shift another on-duty nurse.
- ChangeOperatingTheater (COT): changes the theatre of a patient's surgery.
- ChangeRoom (CR): changes a patient's room for the whole stay.

Null moves are forbidden. Moves are chosen in two stages: a neighbourhood by rate σ, then a move uniformly at random within it. MA and SP are the "disruptive" moves.

**Search (Sec. 5.4, Alg. 1, pp. 14–16).** SA with Metropolis acceptance, geometric cooling and a cut-off.
- The temperature drops every Ns sampled moves, or earlier once Na = λ·Ns moves have been accepted at the current temperature.
- Ns = I / log_α(Tf/T0), where I is the estimated number of iterations within the time limit.
- After a cut-off the unused samples are spread over the remaining levels: Ns += (Ns − ns)/log_α(Tf/T). Na stays fixed.
- The search stops on time (600 s). Tf and I are used only to compute Ns.
- The best solution is returned. No restarts or reheats are described.

**Parameters (Sec. 6.1, Table 3, p. 18).** Tuned with irace on the public instances only: first a broad preliminary exploration, then one joint tuning stage over refined ranges.

| Parameter | Value |
|---|---|
| T0 | 842.2 |
| Tf | 0.248 |
| α | 0.988 |
| λ | 0.170 |
| σMA | 0.308 |
| σSP | 0.288 |
| σCOT | 0.141 |
| σCR | 0.096 |
| σCN | 0.167 |

The authors explain the high T0 by the many weighted objective components and the relaxed constraints.

**Implementation (Sec. 5.5).** C++ with EasyLocal++ v3, g++ 11.4. A Python multiprocessing.Pool runs independent replicates in parallel, one per core (at most 4 cores), and keeps the best. The only exact component is the separate MILP (Gurobi), used for validation and for the small instances.

**Results (Sec. 6.2–6.3).** Setting: 10 runs × 600 s, 4 threads, AMD Threadripper PRO 3975WX.
- **Public i01–i30 (Table 5):** 12 competition UBs improved; average gap to the UBs is 0.8%. It would have qualified for the final with the lowest mean rank. It is strongest on large instances and weaker on small ones than the MILP-based and some local-search solvers.
- **Hidden m01–m30 (Table 6, Fig. 1):** 7 UBs improved; average gap below 1%; lowest mean rank. A regression on ranks (Table 4) shows it significantly better than all five finalists, but only weakly against v777v (p = 0.033). SDU-IMADA, Twente, ORTEC and UGent all have p < 0.001.
- **1-hour runs (iteration-based, 3.6 billion iterations):** 13 new UBs on the public set and 15 on the hidden set, with average improvements of 1.27% and 0.9%. On average the best solution is found after about 570 s of the 600 s.
- **Small instances (Table 7, 10–35 patients, against MILP optima):** the optimum is reached only for 10–20 patients; the gap is 3.6–6.6% for 25–35 patients.
- **Large instances (5–8 weeks, about 1300 patients, Fig. 2):** the iteration count barely falls with size but depends on how constrained the resources are, because many random moves are rejected as infeasible. Cost per patient does not grow with size.

**Authors' conclusions (Sec. 7, pp. 23–24).**
- The key ingredient is the neighbourhood portfolio, which mixes large moves (MA, SP) with small single-assignment moves.
- Efficient exploration of the search space also matters, as do the auxiliary data structures for fast delta evaluation.
- The monolithic MILP is not competitive on the competition instances.
- A simple one-stage SA beats decomposition approaches, including the winner, which the authors found somewhat unexpected.
- The tuned rates confirm that MA and SP are the most important moves (p. 18).
