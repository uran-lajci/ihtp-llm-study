# hyper_heuristic — Davison, Burgess, Hamm, Lowery, Page: "A parallelised hyper-heuristic framework for the Integrated Healthcare Timetabling Competition 2024"

SSRN preprint (not peer reviewed), STOR-i CDT, Lancaster University. No publication year printed (latest references 2025). Code: https://github.com/Mattmandav/IHTC2024 (Sec. 3.1, ref. [7]). The team took part in IHTC-2024 and finished **29th** "based on the public instances", one of 25 submissions feasible on all instances (Sec. 3.2). The team name is not given.

## Method
- **Objective** (Sec. 2): the competition validator (C++) is used as a black-box f(S). It returns the cost if the solution is feasible and a heavily penalised cost if not, so infeasible candidates are never accepted (Sec. 4.1.1). Implementation: Python 3.10.6.
- **Construction** (Sec. 2.1, Alg. 1–3): only mandatory patients are scheduled. They are ordered by earliest admission day, with fewer possible admission days as the tie-break. The procedure loops over days and patients and assigns the first room and theatre where the surgeon, theatre and room have capacity. If some mandatory patients are left over, it starts again with those patients first, until all are scheduled or the time runs out. No optional patients are scheduled at this stage. Nurses are then assigned greedily to each room-shift (only on their working shifts), and maximum workload and skill level may be exceeded. The procedure is deterministic.
- **Low-level heuristics** (Sec. 2.2, Table 2): there are 16 LLHs, and random choices are uniform. Infeasible results are allowed unless stated otherwise.
  - 1–3 insert a non-mandatory patient: (1) with a random day, room and theatre; (2) the patient with the least workload, into a feasible slot; (3) at the earliest available surgeon, with a compatible theatre and room.
  - 4 removes a random non-mandatory patient and 5 removes any random patient. 6 and 7 are compounds: 4+1 and 5+1.
  - 8, 9 and 10 give an admitted patient a random compatible room, day or theatre. 11 (8+9+10), 12 (8+9) and 13 (9+10) chain these changes.
  - 14 adds a random nurse to a random room on a compatible shift, 15 removes a nurse from a room, and 16 moves a nurse to another room (15+14).
- **Framework** (Sec. 2.3, Alg. 4, Fig. 1): a pool of 4 copies of the initial solution runs in 4 parallel processes, matching the competition's 4 cores. In each iteration every process selects an LLH sequence, applies it and runs the acceptance test. The pool best S* is then updated, and every process whose candidate was rejected is reset to S*. The processes are therefore cooperative and restart from the best.
- **Selection** (Sec. 2.3.1):
  - *Random*: a chain of at most k = 2 LLHs, drawn uniformly with replacement.
  - *Q-learning*: tabular. The state is (sequence length, last LLH) and the actions are the LLHs plus "stop". The reward is the cost improvement, γ = 1 and α = 1/N_visits. Exploration is decaying ε-greedy, ε_j = ε_min + (ε_max − ε_min)e^(−λj), with k = 4, ε_min = 0.005, ε_max = 1 and λ = 5e-5.
  - *Monte Carlo RL*: Q is the mean return per state-action pair, updated at the end of each sequence. It uses the same k and ε settings.
- **Acceptance** (Sec. 2.3.2):
  - Improving only: accept if f(S′) < f(S).
  - Record-to-record: accept if f(S′) ≤ f(S*)(1 + ρ), with ρ = 0.01.
  - SA: accept a worse candidate with probability exp(−Δf/(1 − t/T)), where t is the elapsed time and T the time limit. The temperature is therefore time-based, falling linearly from 1 to 0.
- **Parameters**: the values in Table 3 were set "after internal tuning". The tuning procedure is not described.
- **Time and threads**: 600 s per instance, 4 cores, Ubuntu with an Intel Xeon CPU (Sec. 3.1). The paper does not say whether construction time counts towards the limit, beyond the time limit T in Alg. 2.
- **Exact components and decomposition**: none. The search changes patients and nurses jointly.

## Results (Sec. 3)
- **Public instances i01–i30** (Table 4, mean of 20 runs, all 9 selection×acceptance combinations): Random + SA is best on every instance (average rank 1.0, Table 5). Random + improving only is second (rank 2.23) and Random + R2R third (3.43). The Q-learning variants come next (4.1–6.47), and the MCRL variants are last (7.07–7.87). The results are far from the competition best, for example i01: 5639 vs 3842 and i17: 123515 vs 40535.
- **Hidden instances** (30, Sec. 3.2.2, Fig. 3): only Random + SA was run (20 runs), and it is compared with the best of the 5 finalists. The results are mixed, with more variance than on the public instances.
- **Post-competition runs** (Sec. 3.3, Figs. 4–5):
  - Over 2 hours, Random + SA falls much more steeply than Q-learning + improving only. The 10-minute limit rarely let the search converge.
  - Over the first 10,000 iterations Q-learning is competitive, but random selection is still best.

## Authors' conclusions (Sec. 3.3, 4)
- Simple random selection with SA acceptance worked best. The authors' explanation is that no single LLH, or group of LLHs, improves the solution consistently, and that random selection completes many more iterations than the RL selectors.
- The method does not match the winning approaches. The authors still consider hyper-heuristics valuable because they are modular, simple and need no commercial solver.
- **Future work**:
  - randomised, multiple initial solutions;
  - RL starting from an empty or infeasible solution;
  - more LLHs, and more deterministic ones;
  - RL with function approximation.
