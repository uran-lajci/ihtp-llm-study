# thesis_sa: Zanazzo (2026), PhD thesis, Univ. Udine: "A Simulated Annealing approach to solve Integrated Healthcare Timetabling Problems"

**Type:** solution_method. The thesis also describes IHTC-2024 itself (Sect. 6.5). The author is one of the competition organisers, so there is no team and no rank. IHTP is covered in Chapter 6 (pp. 73-108). Chapters 3-5 apply the same framework to MSS, NRP and IPRNPA. Code: https://github.com/eugeniazanazzo/phd_thesis (Sect. 2.2.6, p. 16).

## Method (MNSA: Multi-Neighborhood Simulated Annealing)
- **Framework** (Sect. 2.1.2, pp. 12-13; Alg. 1, p. 17): SA with Metropolis acceptance (worse moves accepted with probability exp(-ΔF/T)) and geometric cooling T←αT. Each step first draws a neighbourhood k with probability σk, then draws a move uniformly within it. **Cut-off:** a temperature level ends after Ns sampled moves or Na = λ·Ns accepted moves, whichever comes first. Unused samples are spread over the remaining levels. The initial Ns is I / log_α(Tf/T0). The search returns the best solution found. No restarts or reheats are described.
- **Time-based version for IHTP** (Sect. 6.4.3, p. 92): stops at a 600 s timeout. A level also ends early once the time spent there exceeds τa = τr/ntr (remaining time divided by remaining temperature levels). The clock starts at the first SA iteration; reading, preprocessing and construction take ≤34 ms. The thesis does not say how I (and so Ns/Na) is set in this version.
- **Representation** (Sect. 6.4.1, p. 89): a per-patient tuple (day, OT, room), set to −1 if postponed, plus a room × shift nurse matrix. Auxiliary structures give O(1) deltas (linear only in length of stay).
- **Hard constraints:** H1 gender, H3 surgeon time, H4 OT time and H7 room capacity may be violated and are penalised. The others are enforced through domains and forbidden moves. Penalties are weighted "typically an order of magnitude" above the objective weights (Sect. 2.2.1, p. 14); the exact IHTP value is not stated.
- **Preprocessing** (pp. 90-91): removes admission days when the surgeon is unavailable. For optional patients it also removes days after a cutoff dc, where delay cost (including a trivial continuity-of-care estimate ≥3) exceeds the cost of not scheduling.
- **Construction** (p. 91): random. All mandatory patients and a random number of optional patients are placed on a random day in their window, a random OT with enough opening time and a random compatible room. Each room-shift gets a random on-duty nurse.
- **Moves** (Sect. 6.4.2, pp. 91-92):
  - MoveAdmission: changes the day; optional patients can be added or removed; OT and room may change with it.
  - SwapPatients: swaps the full tuple of two patients, scheduled or unscheduled, if compatible.
  - ChangeOT
  - ChangeRoom: applies to the whole stay.
  - ChangeNurse: a new on-duty nurse for a non-empty room-shift.
  - Forbidden in every neighbourhood: removing a mandatory patient, OTs with too little capacity, incompatible rooms and null moves.
- **Parameters** (Sect. 6.6.1, Table 6.7, p. 101): tuned with irace (Sect. 2.2.5) on the public instances only, in a single stage together with the rates. Tuning budget not stated. Values: T0=842.2, Tf=0.248, α=0.988, λ=0.170; rates MA 0.308, SP 0.288, COT 0.141, CR 0.096, CN 0.167.
- **Threads and hardware:** each run uses a single core (Sect. 2.2.5), on an AMD Threadripper PRO 3975WX, the same machine used for the competition's final evaluation. Implemented in C++ with EasyLocal++. No exact component in the solver; the Gurobi MILP is used only to compute optima for small instances.

## Results (Sect. 6.6.2-6.6.3, pp. 102-107)
- **Setup:** competition conditions, 10 runs × 600 s.
- **Public i01-i30** (Table 6.8): improves 12 competition UBs. Average gap to UBs is 0.8%. It would have had the lowest average rank. It is strong on large instances and beaten on small ones by MILP and some local-search solvers.
- **Hidden m01-m30** (Table 6.9): improves 7 UBs. Average gap below 1%. It has the lowest mean rank (21.58), significantly better than all finalists (Table 6.10), though only weakly so against v777v (p=0.033).
- **1-hour runs** (iteration-based, 3.6 billion iterations): 13 new UBs on the public set and 15 on the hidden set; mean improvement 1.27% and 0.9%. The best solution was found on average after about 570 of the 600 s.
- **Small instances** (Table 6.11): reaches the optimum only on the smallest ones; gap up to 6.55%.
- **Large dataset** (5-8 weeks, about 1300 patients): the iteration count stays roughly constant and the cost per patient does not grow. Constrained instances waste time on moves that are rejected before evaluation.

## Authors' conclusions (Sect. 6.6.1, 6.7, pp. 101, 107-108)
The authors credit two things:
- The neighbourhood portfolio, which mixes disruptive moves (MA and SP, the highest tuned rates; delaying or unscheduling patients matters most) with single-assignment moves.
- O(1) delta evaluation, which allows many iterations.

They also note:
- The high T0 is needed because deltas are large and to exploit the softened hard constraints.
- Compared with SDU-IMADA, they use one temperature for all constraints and geometric (not linear) cooling.
- Weaknesses: small instances and optimality.
- Future work: combined patient-nurse moves, which are currently missing, and hybridisation with an exact solver (exact nurse assignment, fix-and-optimize).
