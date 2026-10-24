# thesis_metaheuristics_es: Hernández Hernández (2026), Bachelor's thesis (TFG), Universidad de La Laguna

**Type:** solution_method. Written in Spanish, with an English abstract and conclusions. The thesis does not say that the author took part in IHTC-2024. Code: https://github.com/Albertohdez02/TFG-25_26-AlbertoHernandez (footnotes on pp. 16 and 28).

## Method (Ch. 4–5, App. A)
- **Representation (Sec. 4.1, 5.1):** the solution is patient-centric: flat vectors give each patient's room, admission day and operating theatre (OT). Nurse assignments are a flattened [room][day][shift] array. Cached values (room occupancy, OT and surgeon load, nurse workload, room gender, patients per room-day) are updated incrementally whenever a patient is assigned or unassigned. Hard constraints are checked through `IsFeasiblePatientAssignment`, so moves keep the solution feasible.
- **Warm start (Sec. 4.2, 5.2.2):** a randomised guided greedy constructor runs in four phases:
  1. Mandatory patients are placed day by day, least slack to the due day first. The three best rooms (by occupancy, age mix and gender) are shuffled, and OTs are tried from most to least loaded.
  2. Repair: `TryAssignPatientFeasibly`, then `ForceAssignMandatory`, which evicts blocking patients.
  3. Optional patients are shuffled and each is inserted with probability 0.7.
  4. Nurses are assigned greedily with the score +100 per skill deficit, ×10 per unit of overload, −50 for continuity. `EnsureFullNurseCoverage` then fills any uncovered cells.
  
  The result is refined by VNS for a time T_warm (value not stated). It seeds the pheromone: its own decisions get τmax and all other feasible positions get τmin.
- **ACO (Alg. 5.1, Sec. 5.3–5.4, App. A.1–A.2):** combines MAX–MIN Ant System (deposit 1/c* on the best-so-far solution only, bounds τmax=1/(ρc*) and τmin=τmax/(factor·P), reset to τinit after k_stag iterations without improvement) with the ACS pseudo-random-proportional rule (take the argmax of τ^α η^β with probability q0, otherwise roulette).
  - There are three marginal pheromone matrices: τday[p][d], τroom[p][r] and τnurse[shift][nurse].
  - Heuristics have the form η=1/(1+penalty). η_day and η_room are precomputed. η_nurse is dynamic (skill deficit, overload, continuity).
  - Order of construction: mandatory patients by slack, then optional patients in random order. For each patient the ant picks the day, then the room. The OT is the most loaded open one; it is not learned.
  - If the choice is infeasible, the ant tries other rooms, then other days in score order, then the repair routines (mandatory patients only). Nurses are chosen per occupied cell after the patients are placed.
  - Each ant's solution is refined by VNS-ILS. Ants run in batches on **4 threads**, each on its own copy, and share the pheromone between iterations.
- **VNS-ILS (Alg. 4.2, Tables 4.1–4.2):**
  - **Descent:** first-improvement, only strictly improving moves are accepted. The operator list is shuffled at every pass, patients are scanned in random order, and the pass restarts after each improvement. After every non-nurse move, nurse coverage is restored and the cost re-evaluated.
  - **Atomic operators:** ChangeRoom, ChangeDay, ChangeOT, Relocate (at least two of day/room/OT change; capped number of combinations), SwapRooms, SwapDays (capped number of pairs), ToggleOptional (up to 50 insertion positions), ChangeNurse (capped number of cells).
  - **Compound operators** (take a snapshot, apply the chain, evaluate at the end, restore if worse; inspired by SDU-IMADA): KickPatient (30 optional patients × 40 destinations; evicts the blocker and relocates it), ReorganizeDay (rebuilds the 3 days with the most surgeon/OT overload), SwapNurseBlock (swaps the nurses of two rooms over 3 consecutive days of the same shift; 30 tries).
  - **ILS:** perturbation always starts from the best solution. It moves clamp(λ·|scheduled|, fmin, fmax) random patients to random feasible positions. Defaults are 10%, 4 and 25 (p. 18). Table 6.4 lists the tuned values as factor 0.11, base 3, max 5.
  - **Stopping (Ch. 4 version):** 5000 iterations, 15 perturbations, or the time limit.
- **Final polish (Sec. 5.2.4, Alg. A.3):** the remaining time T_ref (value not stated) goes to hill climbing on nurses only, with patients fixed. It uses ChangeOneNurse (best improvement per cell), SwapTwoNurses (same shift, cap 200) and PromoteContinuity, for at most 20 passes.
- **Exact components:** none.

## Parameters and tuning (Sec. 6.4, Table 5.1, Table 6.4)
- **Defaults:** n_ants 12, α 1, β 2, ρ 0.10, q0 0.90, k_stag 15.
- **Tuning:** irace on i01–i30. It used 86,360 s, 5 iterations, 1000 experiments and 126 configurations.
- **Elite configuration (used for all reported results):** n_ants 6, α 1.32, β 1.35, ρ 0.20, q0 0.94, tau_min_factor 12, stagnation_k 21, swap pairs 344, relocate 133, nurse positions 439, compound operators on.

## Ablation (Sec. 6.3, Table 6.3)
- **Setup:** VNS only, started from a random construction, on i04, i08, i26, m06, m11 and m29.
- **No local search:** cost rises by 308% on i04 and 60% on i08, and by about 7–9% on large instances.
- **Removing one operator:** removing SwapDays hurts most (+3.4%) even though it accounts for only 7.4% of accepted improvements. ChangeRoom is used most (22.6%) but is partly redundant with Relocate. ChangeNurse made 0 improvements, and removing it slightly improved the cost (−0.9%).
- **ChangeNurse status is inconsistent:** Sec. 6.3 says this result justifies disabling ChangeNurse in the final VNS. However, irace still tunes vns_nurse_pos, and Ch. 7 lists removing it as future work, so it is unclear whether it was active in the final runs.

## Results (Sec. 6.5–6.6, Tables 6.5–6.9, App. B)
- **Setup:** 10 runs × 10 min per instance, at most 4 threads, on an i5-13600KF. Baseline: the GA from Almenara's earlier thesis, with encoding A and its elite settings.
- **Preliminary (Table 4.3):** greedy + VNS on test01–test10 finished above the reference values on every instance (e.g. test10: 69,839 vs 49,444).
- **Public set (i01–i30):** the ACO has the lower mean on 25/30 instances, the difference is significant on 27/30, and the mean Cliff's δ is −0.59. Its best cost averages **27%** above the best known solution (range 2–67%); the GA averages 32.4%.
- **Hidden set (m01–m30):** lower mean on 24/30, significant on 27/30, δ −0.63. Its best cost averages 28% above the best known solution (range 4–74%); the GA averages 38%.
- **Overall:** the ACO is better on 49/60 instances and feasible in all 600 of its runs; the GA is infeasible on some runs of i16, i20, i24, i28, m16 and m24. The ACO loses mainly on large instances. Against GA encoding B, the ACO wins on every instance by about 29% on average.
- **Cost breakdown on m29 (Table 6.9):** the ACO's weaknesses are ExcessiveNurseWorkload (4,736 vs 410 for the GA) and PatientDelay (41,982 vs 7,305 for the best known solution, explaining more than 90% of the gap).

## Authors' conclusions (Ch. 7)
- The local search is essential, and a variety of neighbourhoods should be kept.
- Nurse workload is the weak point, because a greedy coverage routine fills nurses without balancing their load.
- Admission delay accounts for most of the remaining gap to the best known solutions.
- Future work: a dedicated nurse-balancing phase, a neighbourhood that systematically moves admissions to the earliest feasible day, and hybridisation with exact methods, with the ACO used to solve subproblems.
