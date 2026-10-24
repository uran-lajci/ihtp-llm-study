# parallel_cp_sa: Kletzander (2026), "Parallel Constraint Programming and Simulated Annealing to solve the IHTP"
Operations Research, Data Analytics and Logistics 47, 200512. Single author (TU Wien). Code: https://gitlab.tuwien.ac.at/lucas.kletzander/ihtc_rust (footnote 2, p. 8).

**Type:** solution method (CP + SA hybrid running on 4 threads). An earlier version (a weaker CP model solved with CP-Sat, untuned SA in Python/PyPy) took part in IHTC-2024 and **ranked 15th**. The team name is not stated (Sec. 5.3, p. 11).

## Method
- **Preprocessing (Sec. 2, p. 2):** surgeon daily capacity is capped at the total OT capacity of that day. Optional patients get an artificial due date dd_p = min(rd_p + floor(w_EUP/w_PD), |D|-1).
- **CP models (Sec. 3):** a MiniZinc model with s_p (selected), a_p, r_p, o_p. Gender is modelled as pairwise disjunctions; the alternative "AltGender" was ~18% slower with Huub. Room capacity uses `cumulative`, with start 0 for patients not in the room ("AltCumul" was ~37% slower). Unselected patients are fixed to rd_p and their smallest compatible room. Three variants: *mandatory* (only mandatory patients, satisfaction), *count* (minimise unscheduled patients), *delay* (w_EUP·unscheduled + w_PD·total delay). An interval model for Optal CP (commercial) is also given (Sec. 3.2). Solvers were compared single-threaded with 10 min each (Tables 3–5): Chuffed, CP-SAT, Huub, Optal CP. **Huub** was chosen: it is open source and found feasible solutions for all instances and models (Sec. 3.3.3, p. 6). Adding room age mix (AltRAM) or the full problem (AltAll) was too slow.
- **Greedy nurse assignment (Alg. 1, Sec. 4.1):** goes day by shift by room. Rooms are sorted by descending maximum required skill. Each slot gets the available nurse with the smallest objective delta (first one on ties).
- **SA (Alg. 2, Sec. 4.2):**
  - Moves are drawn at random in proportion to weights. A move that creates new hard violations is always reverted. Otherwise Metropolis acceptance, exp(-δ/t).
  - t ← t·t_factor every iteration. After nni iterations without improvement the temperature is reheated; if inc_heat is true, t_start grows by t_origin first. At a reheat, if cost > best·reset, the search returns to the best solution.
  - The best solution is compared lexicographically: unassigned mandatory patients first, then the weighted cost.
  - Evaluation is fully delta-based, with per-day/room/shift counters (Sec. 4.2.1).
- **Moves (Sec. 4.2.1):** ExchangeNurse (random slot and room, random nurse who can cover the slot), UpdatePatient (random new day/room/OT), UpdateDay, UpdateRoom, UpdateOT (change one part, keep the others), RemovePatient (optional patients only), AddPatient (random unassigned patient with random day/room/OT). Mandatory patients are never removed.
- **Parallelisation (Sec. 4.3, Fig. 3):** 4 threads communicating over channels.
  - The *main* thread solves *mandatory*, runs greedy nurses, then SA.
  - *CP1* solves *count* and *CP2* solves *delay*. They send each improving solution to the main thread, which completes it with greedy nurses. If it beats the previous best under the full objective, SA restarts from it (t and t_start reset to t_origin).
  - The *heuristic* thread starts SA from an empty solution. It always receives the global best, which also resets the filter in the main thread so that even worse CP solutions are accepted for diversification.
  - The main thread validates and returns the global best.
- **Tuning (Sec. 5.1, Table 6):** irace 4.3, 10 000 evaluations, tuned on the 30 competition instances; hidden and test instances used for validation. Tuned values: nni=100 000, t_factor=0.9999999, t_start=100, inc_heat=true, reset=1.2569. Tuned weights: nurse 0.0676, update 0.0312, day 0.3262, room 0.0740, OT 0.3131, remove 0.0560, add 0.1319.
- **Final configuration EQW (Sec. 5.3):** the tuned parameters but with the untuned default weights: nurse 0.25, update 0.1, day/room/OT 0.05 each, remove 0.25, add 0.25.
- **Implementation and runs:** Rust 1.91; Xeon Silver 4314; 10 min limit, 4 threads, 10 runs per instance (Sec. 5).

## Results
- **Ablation (Sec. 5.2, Figs. 4–5; Friedman + Nemenyi tests):**
  - EQW was significantly better than Tuned, even on the instances used for tuning. The gap appears mostly at 100–300 s and final gaps are similar. The author suggests tuning on an anytime measure.
  - NRH (no reheating) was about the same as Tuned, so reheating is not needed.
  - SPU (only full patient updates) was significantly worse, so the partial-update moves matter.
  - Main-only: the CP restarts have no significant effect on final quality. Still, they gave new best solutions for 64/70 instances (in all 10 runs for 44 instances) and sped up early convergence.
  - Heu-only (no CP): not feasible in 13.4% of runs, which shows why starting from CP is important.
- **Gaps to reference solutions (Table 7, EQW):**

| Instance set | Best gap | Average gap |
|---|---|---|
| test | −3.7% | −2.5% |
| competition | 6.6% | 8.0% |
| hidden | 7.1% | 8.4% |

  Gaps grow with instance size (small 1.9/3.2% up to xlarge 8.0/9.2%). The reference solutions come from other machines, so direct comparison is limited.
- **Sub-objectives (Table 8):** patient delay and unscheduled patients make up ~74% of the cost and are the main room for improvement. Continuity of care is close to the reference solutions. RAM and ST are much worse, but each is only ~1% of the cost.

## Author's conclusions (Sec. 6)
- CP finds feasible solutions quickly and reliably.
- SA with several neighbourhoods gives solutions within ~10% of the best known.
- The extra CP solutions help early in the run but give no significant improvement at the end.
- Future work: more CP time, warm-starting CP from SA, a portfolio of CP solvers or models, and problem-specific LNS (e.g. by room or by a subset of days).
