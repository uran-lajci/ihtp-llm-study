# multi_stage_ilp — Bortoletto, da Silva, da Silva, Marão, Romero, Saraiva, Schouery (2026)

*Multi-stage integer linear programming framework for integrated healthcare planning*, Operations Research, Data Analytics and Logistics 47 (2026) 200506 (special issue "IHTP"). Type: solution_method (a matheuristic made of exact ILP stages). The Multi-stage model "constitutes the final algorithm submitted to the competition" (Sec. 6, p.10). The paper gives no team name and no final rank. Code: https://github.com/GCORG-TEAM/IHTC_comp_code (p.10).

## Method
- **Base ILP, the "Big Model" (Sec. 3, pp.3–5).** It uses *patient copies* p_d, one for each possible admission day. With them the skill and workload requirements become constants and the nurse constraints stay linear. Variables: PR (copy, room), PT (patient, day, OT), NR (nurse, room, shift), AGap for age mix, KSlack, NCount, WSlack, TOpen, STransfer, U. Delay is modelled as the coefficient (d−Release_p) on PR, not as a tardiness variable, because the authors observed that this gives a much stronger LP bound (p.4).
- **Two-stage (Sec. 4).** Stage 1 solves PAS+SCP (constraints 2–18) without the nurse costs. Stage 2 then solves the NRA with the stage-1 values fixed. The **Arc-Flow reformulation** of SCP (Secs. 4.1–4.2) has one surgeon graph per (surgeon, day) with surgery, transfer, start and end arcs, and one OT graph per (OT, day). Graph reduction (Sec. 4.4): surgeries are assumed to be in non-increasing duration order; arcs are filtered with bounded-knapsack dynamic programming; an end arc is dropped at any vertex with out-degree >1; durations and capacities are divided by the per-day gcd.
- **Multi-stage (Sec. 5, pp.8–10), the main method.**
  - **Stage A** (aggregated OT and room): one super-room per gender and one super-OT per day. The per-day OT arc-flow is a variable-sized bin packing with limits on the number of OTs of each capacity (constraints 35–37). The objective covers open OTs, delay and unscheduled patients only (38). Super-room partition: a greedy split of rooms proportional to the gender shares (rooms with occupants are fixed, empty rooms are added up to the target T_g), followed by a corrective procedure that moves the smallest feasible room. The partition is kept until the last occupant leaves, and the correction is rerun on the day after.
  - **Stage B** (flow disaggregation): the weak OT model (13–18) with the surgeries fixed, minimising surgeon transfers. It is run for only a few seconds.
  - **Stage C** (room disaggregation): the PAS model (2–12) on the copies chosen in A, minimising age mix + delay + unscheduled (39). Patients that cannot be placed have their surgeries removed. The authors report that all mandatory patients could always be kept. If the model has more than 5·10³ variables it is split: C1 has no age-mix term, then C2 fixes the RG room-gender variables and uses the full objective.
  - **Final stage**: NRA (19–25) on the fixed patient assignment.
- **No local search, moves, acceptance rule or restarts.** All stages are ILPs solved with Gurobi 11 from Python 3.10.12.
- **Time and threads (p.10):** 10 min and 4 threads, following the competition rules. Stage A 120 s, B 30 s, C 120 s (C1 90 s, C2 the rest); the nurse stage gets the remainder, at least 270 s. For the 2-stage models, stage 1 has 250 s. Hardware: 2× Xeon E5-2630 v4, 64 GB. The paper does not say how these time limits or the 5·10³ threshold were chosen (no tuning is described).

## Results (Sec. 6.2, Tables 5–6, Figs. 4–5, pp.10–13)
- 60 instances: i01–i30 and the hidden m01–m30. Results are given as ratios to the BKS of the five competition finalists.
- **Big Model:** omitted. Its LP is weak and it needs too much memory, so it found no feasible solution on most instances.
- **Feasible solutions:** 2-stage 43/60, 2-arc-flow 41/60, Multi-stage 59/60 (no solution for m04).
- **Mean cost / BKS:** 2-stage 2.3, 2-arc-flow 1.9, Multi-stage 1.09. Multi-stage beats the BKS on i13 and m19 (0.98).
- **Performance profile:** at τ=1.2, about 80% of instances for Multi-stage against fewer than 40% for the others.
- **By cost component (Table 6):**
  - Strong: PatientDelay (better than the BKS on 36 of 59, mean ratio 1.01) and OpenOperatingTheater (26 better, mean 0.99).
  - Weak: ExcessiveNurseWorkload (median 2.74, mean 11.81, only 1 better) and RoomSkillLevel (mean 1.87).
  - RoomAgeMix: better than the BKS on 30 instances but with a high standard deviation (2.42).

## Authors' conclusions (Sec. 6.2, Sec. 7)
- Decomposition plus aggregation and disaggregation is what made the approach scalable and robust. The decomposition is "critical for avoiding poor-quality local optima", and Stage A's aggregated planning is "highly effective".
- The arc-flow model is stronger and does better on small and medium instances, but it becomes too large for very large ones.
- The main weakness is the sequential design: nurse costs are decided last, when earlier stages have already narrowed the options.
- Proposed future work: an iterative loop that re-optimises the patient schedule using the nurse stage, a surrogate nurse cost in the early stages, and stochastic elements.
- Instance features did not predict performance; patients per nurse showed only a weak correlation (Sec. 6.1).
