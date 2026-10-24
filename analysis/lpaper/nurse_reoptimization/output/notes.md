# nurse_reoptimization — Gippini Requeijo (2026), arXiv:2610.00044v1 [math.OC]

**Type:** `bounds`. A short note (6 pp.) by a single author (Team Banzai S.L., Madrid). It reports five improved best-known upper bounds for IHTC-2024 instances. The author did not take part in the competition. The paper says plainly that it does "not propose a new solution method for the integrated problem" (Sec. 1). It calls the procedure "a post-processing step, not a solver" (Sec. 4).

## Method (Sec. 3)
- **Starting point / construction:** there is no construction of its own. Each run starts from the feasible best-known solution published on the living IHTC-2024 upper-bound page (consulted 19 and 22 Aug 2026; Sec. 2).
- **Decomposition:** every patient-side decision is fixed: admission day, room for the whole stay, operating theatre, and which optional patients stay unscheduled. Cost components that depend only on these are then constant. The remaining problem is assigning nurses to (room, shift) pairs.
- **Exact component:** the residual problem is written as a constraint program and solved with CP-SAT (Google OR-Tools 9.15.6755, Python 3.14). The budget is **180 s per instance with 4 threads**. The model is solved from scratch: no warm start from the published nurse assignment, and no cut requiring a lower cost. The paper does not give the model itself (variables, constraints, objective encoding), nor how hard constraints are encoded. Both are unknown.
- **Acceptance:** a result counts only if CP-SAT proves optimality. The full solution is then re-checked with the official validator and kept only if it is feasible and strictly cheaper than the published bound.
- **No local search:** there are no moves, no temperature or other parameters, no restarts and no tuning. The only parallelism is inside the solver (4 threads).
- **Hardware (Sec. 4):** AMD Ryzen 7 7800X3D, pinned to 4 physical cores. The machine was shared with other work, so CPU contention was present. The author says this could only have affected the instances that did not close.

## Results (Sec. 4, Table 1)
- The procedure was run on all 60 published solutions (i01–i30, m01–m30). The nurse layer was proven optimal on **9 of 60**.
  - In 4 of these the published solution was already optimal in the nurse layer (i01, i03, i06, m02).
  - In the other 5 it could be improved.
  - The 51 remaining instances were not proven optimal within the budget.
  - All 9 closed instances are small (28–105 patients, at most 10 rooms). None of the 46 instances with more than 105 patients closed.
- New upper bounds (previous → new; time to prove optimality):

| Instance | Previous | New | Gain | Time |
|---|---|---|---|---|
| i02 | 1264 | 1263 | 0.079% | 0.5 s |
| i05 | 12760 | 12744 | 0.125% | 6.5 s |
| m01 | 3384 | 3380 | 0.118% | 1.2 s |
| m03 | 6697 | 6692 | 0.075% | 0.4 s |
| m04 | 3318 | 3315 | 0.090% | 154 s |

  All five have 0 hard-constraint violations. Gaps to the lower bounds of Guericke et al. [5] range from 0.81% (i05) to 30.31% (m04).
- The organizers updated the benchmark page with the files on 25 Aug 2026; the m04 cost cell was still shown as 3318 (Sec. 4).
- The solutions are on Zenodo (DOI 10.5281/zenodo.22061899). The **code is not released** (Sec. 6).

## Authors' conclusions (Sec. 5)
- Where the residual nurse problem can be solved at all, it is easy: four of the five improvements were proven in 6.5 s or less.
- Even so, 5 of the 9 closable published solutions were suboptimal in the nurse layer. The author reads this as a sign that the nurse layer is "systematically under-exploited in the final polishing stage" of strong methods, including those of finalists.
- The large remaining gaps to the lower bounds show that the main difficulty is on the patient side.
- **Limitations:** the gains build on other teams' base solutions. A longer budget would probably close more instances.
- **Prior work:** the same exact nurse step is Phase 3 of Team Twente's solver [5, Secs. 4.4, 5.5], and the same two-step structure appears in Team 42's public repository [9]. What is new here is applying it afterwards to the published best solutions.
