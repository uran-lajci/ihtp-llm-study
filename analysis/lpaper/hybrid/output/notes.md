# hybrid — Guericke, van der Hulst, Karimpour, Schrader, Walter: "A hybrid solution approach for the IHTC 2024" (arXiv:2511.04685v2, May 2026)

**Type:** solution method from Team Twente, which came **3rd** among the five IHTC-2024 finalists (abstract, Sec. 1). Code: https://github.com/discopt/ihtc-twente (Sec. 5.1, ref. [10]). Python with Gurobi 12 and the OR-Tools CP solver.

## Method (Sec. 4, Fig. 2, pp. 5–12)
- **Decomposition** into four subproblems solved in sequence: patient admission, then patient-to-room, then patient-to-OT (one per day, independent of rooms), then nurse-to-room (only soft constraints, so always feasible) (Sec. 4, p. 5). Four threads share a pool of partial solutions. The pool picks which partial solution goes next by its objective value so far (Sec. 4.3, pp. 6–7).
- **Preprocessing** (Sec. 4.1): admission days are limited to release day..deadline. Days where the surgeon's capacity is smaller than the surgery time are removed, and so are days where delay plus continuity-of-care cost exceeds the postponement cost.
- **Phase 1** (Sec. 4.2, pp. 5–6): 3 threads solve a small MIP (1)–(3) for each (patient, day) pair. It gives a lower bound β on skill-mismatch plus continuity-of-care cost. Meanwhile 1 thread runs the admission MIP with the trivial β = 3. Phase 1 has no time limit and usually takes less than 30 s (Sec. 5.2).
- **Phase 2** (Sec. 4.3, pp. 6–11):
  - **Admission MIP** (4)–(13) in Gurobi. The objective is β plus delay, postponement, an aggregated nurse excess-workload lower bound and opened OTs, using aggregated surgeon, OT and bed capacities. Every solution found in the callback goes into the pool.
  - **Reduced bed capacity ϱ:** the bed capacity is reduced by ϱ, starting at 0. If 6 admission solutions with ϱ = k have no feasible room assignment, the MIP is restarted with ϱ = k+1. The dual bound is a valid lower bound only while ϱ = 0.
  - **Room assignment** is a CP model (14)–(19) in OR-Tools: it minimises age mix and enforces one gender per room. It runs on 2 threads for at most 5 s. CP replaced the MIP because the MIP's LP relaxation does not see the gender constraint.
  - **OT assignment** is one MIP (20)–(24) per day, 1 s per day. Its surgeon term counts surgeon–OT pairs, which differs from the official transfer count only by a constant.
  - **Nurse SA** (Alg. 1) runs on 1 thread, once per partial solution:
    - Start: greedy. Each nurse gets rooms while within capacity, then any remaining rooms go to the least-loaded nurse.
    - Single move (nurse change): pick a room and shift uniformly at random and evaluate the delta Φ of every available nurse. The deltas are normalised to [0.02, 1.02] (26), and the new nurse is chosen with probability proportional to that value (27).
    - Acceptance: Metropolis. Start temperature T0 = 0.05·obj(X0)/ln 2, i.e. a solution 5 % worse is accepted with probability 0.5 (25). Geometric cooling with factor 0.999 per iteration.
    - Stops after 15 s or 5000 iterations without improvement. Seed 0.
    - Delta evaluation uses kept counters for workload, nurse–patient assignment counts and skill mismatch (p. 11).
- **Phase 3** (Sec. 4.4, p. 11): a full nurse-to-room MIP (28)–(31), warm-started with the SA result and solved with Gurobi's barrier method only. It runs on the complete solutions in order of increasing cost, on 4 threads. Benders decomposition was tried for this step without success.
- **Time and tuning** (Sec. 5.2, p. 13):
  - 300 s for Phases 1+2 and 300 s for Phase 3.
  - The authors "briefly experimented" with the time limits of the components. Parameters were deliberately not tuned per instance.
  - The algorithm is not deterministic because of the interacting threads.
  - The published code fixes errors in the competition code, among them the normalisation of the nurse probabilities and thread timing (Sec. 5.1).
- **Rejection variant** (Sec. 4.5, developed after the competition): every admission solution is cut off with a no-good constraint (33). The constraint is relaxed by a heavily penalised variable h, so the solver keeps a feasible point for its heuristics.

## Results (Sec. 5, Tables 5–7)
- **Instances:** i01–i30, m01–m30, small01–09 and l35_1–l56_6. Each instance was run 10 times and averages are reported. Hardware: Xeon Silver 4314, 8 cores reserved for the 4 threads.
- **Gaps to the best known solutions at 10 min:** mostly a few %. Large gaps on m01 (178 %), m04 (200 %), i13, i17 and m27. Lower bounds are given for all instances; the authors believe they are among the best of the competition.
- **1 h runs** (all time limits ×6) improve the larger instances. The best known solutions are improved on m06, m14 and m21. Some runs are slightly worse (up to 0.5 %), and m29 is 20 % worse.
- **Infeasible runs:** no solution on small02, 05, 06 and l35_6, and some runs fail on m26, m28, m30 and some l49/l56 instances.
- **Where the large gaps come from** (Sec. 5.4): either more unscheduled patients, because the admission MIP struggles to find admissions with a feasible room assignment, or high nurse costs. Delays are usually lower than in the best known solutions.
- **Phase 3 MIP** improves the nurse cost on all instances (0.1–66.7 %), but by less than 5 % on 29 of the 60 instances, so the SA comes fairly close to the MIP (Sec. 5.5).
- **Rejection variant** (Sec. 5.6): it produces many more admission solutions. It helps on smaller instances and is clearly worse on large ones.

## Authors' conclusions (Sec. 6, p. 18)
- The decomposition lacks feedback from room infeasibility to admission. The ϱ heuristic should be replaced by communicating the reasons for infeasibility, as in logic-based Benders decomposition.
- Exact nurse assignment is hard because continuity of care and excess workload pull in opposite directions in the LP relaxation; cutting planes are an open problem.
- The SA could get richer neighbourhoods and multiple runs with different starts and seeds.
- A multi-stage approach exploits parallel threads well, and more parallelism could pay off.
