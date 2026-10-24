# competition — Ceschia, Rosati, Schaerf, Smet, Vanden Berghe, Zanazzo (2025)

"The Integrated Healthcare Timetabling competition 2024", *Operations Research, Data Analytics and Logistics* 45 (2025) 200481. Type: **competition** (written by the organisers). The paper proposes **no solution method of its own**, so `method.csv` has only its header row.

## Content
- **Problem (Sec. 2, pp. 2–4):** the IHTP joins patient admission scheduling, nurse-to-room assignment and surgical case planning. The decisions are the admission day (or postponing an optional patient), the room, the OT, and one nurse per occupied room and shift. Hard constraints H1–H8 and soft constraints S1–S8, with soft weights that differ per instance. Occupants are fixed boundary data (Sec. 2.4).
- **Rules (Sec. 3, App. C–D):** adjudication in two stages, as in ITC-2007.
  - Finalists were chosen by mean rank on the public instances. Any hardware was allowed in this stage.
  - The organisers then ran the finalists' solvers 10 times per hidden instance on an AMD Threadripper PRO 3975WX. The limit was 10 min wall time with up to 4 threads (Rule 4).
  - Commercial software was allowed if it has a free academic licence.
  - An infeasible solution gets the worst rank.
- **Datasets (Sec. 4, Tables 1–2):** made with a parametric generator, with points chosen from a Hammersley point set. There are 30 public instances (i01–i30), 10 test instances and 30 hidden instances (m01–m30). The horizon is 14, 21 or 28 days. The validator is C++ source (App. B).

## Participants (Sec. 5.1, Figs. 3–4)
- 113 people in 32 teams from 16 countries took part.
- By single category: 16 MILP teams, 2 CP teams and 8 metaheuristic teams. 3 teams combined MILP with metaheuristics and 2 combined CP with metaheuristics.
- 19 teams used commercial solvers. Gurobi was used by 18 teams; CP-SAT by 4.
- According to the paper, every MILP approach decomposed the problem in some way.
- Most metaheuristics were multi-neighbourhood local search, with SA, tabu search or first-improvement acceptance.

## Finalists (Table 3, App. E, p. 13)
- **ORTEC:** a constructive heuristic gives a warm start to Gurobi. The MILP is solved in full or as subproblems with some variables fixed.
- **SDU-IMADA:**
  - First removes assignments that cannot lead to feasible solutions.
  - Uses eight neighbourhoods and evaluates hard and soft constraints lexicographically.
  - Acceptance is SA or ILS.
  - Four configurations run in parallel and the best result is kept.
- **Twente:** works in three stages using 4 threads:
  1. computes bounds;
  2. computes subproblem assignments with MILP, CP and SA;
  3. solves a MILP to improve the nurse assignment for the 4 best solutions.
- **UGent Mippets:** builds a greedy initial solution, then runs local search with 7 "classic" and 4 IP-based neighbourhoods.
- **v777v:** solves a compact MILP in two stages.
  1. Initial solutions are built while ignoring some variables and constraints.
  2. The full model is then solved repeatedly, each time fixing a different set of related variables.

## Results (Sec. 5.2–5.3, Tables 4–7)
- **Public stage (Table 4):** SDU-IMADA ranked 1st, with an average gap to the best known value of 1.70% and 13 best-known values. UGent Mippets and v777v followed.
- **Final ranking on hidden instances (Table 5):** 1 v777v (average rank 19.16), 2 SDU-IMADA (19.89), 3 Twente, 4 ORTEC, 5 UGent Mippets. SDU-IMADA won the open-source prize.
- **Gaps on hidden instances (Table 6):** SDU-IMADA had the lowest average gap (1.12% for min, 1.99% for average). v777v reached the most best-known values (13).
- **Statistics (Table 7):** a linear model on the ranks shows SDU-IMADA and v777v are significantly better than the other three finalists, and largely equivalent to each other.
- No instance was solved to proven optimality.

## Authors' conclusions (Sec. 6)
- No algorithm dominates on all instances.
- The two-stage procedure worked well. Different hardware in stage 1 threatens fairness, and the authors suggest identical virtual machines.
- They suggest statistical tests for deciding winners.

Not stated: details of any method beyond App. E, such as parameters, moves or how parameters were tuned.
