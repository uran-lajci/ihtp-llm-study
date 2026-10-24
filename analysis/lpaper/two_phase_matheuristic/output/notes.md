# two_phase_matheuristic: Ciccarelli, Di Biase, Furini (2025), "A Two-Phase Matheuristic for the IHTP" (HIPPO)

**Type:** solution_method. The paper is an SSRN preprint dated 15 Nov 2025, submitted to *ORDAL* and not peer reviewed. It does not say that the authors took part in IHTC-2024 and gives no team name or rank. No code link is given.

## Method (Sec. 3–4, Appendix A)
- **Integrated MILP (Sec. 3):** a full model with constraints (1)–(27) and an 8-term weighted objective (28)–(36) using the instance weights g. The authors call it intractable on the benchmark. The bottleneck is the linking variables ϑ_ikms (patient, admission day, nurse, shift), constraint (24) (Sec. 4.1). No results are reported for this model.
- **HIPPO, two sequential MILPs, no feedback between them (Sec. 4, Fig. 2):**
  - **Phase 1, PAS+SCP (Sec. 4.2, A.1):**
    - Variables: α (admission room and day), υ (occupancy), δ (delay), binary φ/μ for female/male presence in a room-day, continuous π^max/π^min for the age range, γ (theatre on the admission day), ι (open theatre), ψ and τ (surgeon transfers, τ ≥ Σ_o ψ − 1).
    - Objective (37): g1·f1 + g5·f5 + g6·f6 + g7·f7 + g8·f8 − λ·Σ_jk(φ_jk + μ_jk). The last term is a regulariser that rewards occupied room-days, which spreads patients over rooms to make the nurse phase easier.
    - λ = 100 for all instances, "based on preliminary tuning experiments" (Sec. 5). No further tuning details are given.
  - **Phase 2, NTR (Sec. 4.3, A.2):**
    - α, υ, φ and μ are fixed from Phase 1 (only feasibility is needed).
    - Variables: ζ (nurse to room and shift), χ ≥ ῡ·ζ, exactly one nurse per occupied room and shift, η_im ≥ χ_ims (distinct nurse-patient pairs), and skill and workload violations computed directly from the fixed admission day k̄_i. This removes the O(t²pn) ϑ variables.
    - Objective (42): g2·f2 + g3·f3 + g4·f4.
- **Preprocessing:** variables are removed for days outside the admission window, incompatible rooms and unavailable nurses ((13)–(15), (27)).
- **Hard constraints** are MILP constraints. The authors claim that any feasible Phase 1 solution can always be completed in Phase 2 (Sec. 4.1).
- **Not used:** local search, moves, metaheuristic, restarts or warm starts. None is described.
- **Solver, time and threads (Sec. 5):**
  - Python 3.10 with Gurobi 9.5.1 at default settings, 3600 s per phase (7200 s in total).
  - Hardware: Intel Xeon Gold 6226R, 256 GB RAM.
  - The thread count is not stated.
  - The authors stress that the setup is not the competition's and that the method is not a competition-ready tool.

## Results (Sec. 5.2, Tables 4–5, B.6)
- **Instances:** i01–i30. Feasible solutions for 28 of 30; none for i24 and i28.
- **Gap to best-known:** computed as the difference divided by the larger of the two values.
  - 12 of 28 instances are within 5% and 15 of 28 within 10%. Median 7.0%, mean 16.8%.
  - By size class (median): small 0.9%, medium 5.4%, large 28.1%.
  - Closest instances: i11 0.11%, i06 0.15%, i18 0.64%.
- **Against competition averages:**
  - Better than the mean of all participants on 24 of 28 instances. It is worse on i17, i22, i26 and i27, all with Phase 1 gaps above 100%.
  - Better than the finalist mean on 4 instances (i09, i10, i14, i15).
- **Gurobi optimality gaps at termination (Table 5):**
  - Phase 1: mean 65.4%, median 19.5%, maximum 376.7%; 2 of 28 proven optimal.
  - Phase 2: mean 5.3%, median 3.6%, maximum 15.1%; 7 of 28 proven optimal.

## Authors' conclusions (Sec. 5.2.1, 6)
- They see the decomposition as sound. The loss on large instances comes from Phase 1 being hard for a general-purpose MILP solver: poor patient placements carry over and cannot be recovered in Phase 2.
- Future work they propose:
  - better (specialised) solvers for Phase 1;
  - feedback between the phases, for example local search on room assignments followed by re-optimising the nurses;
  - multi-start over diverse Phase 1 solutions;
  - a better proxy than the λ regulariser, which they say works empirically.
- They give no ablation of λ or of other components.

## Inconsistencies in the paper
- In Appendix A.1, constraints (A.1f)–(A.1g) are printed with ≥ instead of the ≤ used in (8)–(9).
- Sec. 4.3.1 cites "(22)" for nurse availability; the availability constraint is (27).
