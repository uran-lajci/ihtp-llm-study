# anticipatory_mip — Witteborg, Wetzel, Römer (2026), ORDAL (journal pre-proof)

**Type:** solution method (pure MIP, Gurobi). In Table 8 (p. 32) the authors' methods are listed as "Bielefeld Healthcare Optimizers", next to the IHTC-2024 finalists. The text never says outright that the team took part, and gives no final rank. No code link.

## Method
- **Decomposition (Sec. 3–4).** The IHTP is split into PAT (admission day), SCP (theatre), PRA (room) and NRA (nurse to room per shift), following the "staircase" structure of decisions vs. constraints (Table 1). The myopic baseline **M** uses three MIP stages: (1) PAT+SCP, with an aggregate daily bed-capacity constraint (3) and symmetry breaking that opens theatres in decreasing order of capacity (8); (2) PRA, which may unschedule optional patients at their penalty to restore feasibility (14); (3) NRA, with extra workload, skill deficit and continuity of care (22)–(29). Decisions from earlier stages are fixed for later ones.
- **Anticipation (Sec. 5).** Earlier stages get aggregated surrogate terms for the costs of later stages:
  - **F**, block-based flow (5.1.1): room-block variables X_k^K per (interval, capacity class, gender), with flow balance (30)–(35) on gender-specific beds.
  - **Continuity-of-care bound** (5.1.2): a lower bound ĉ_coc per (patient, admission day), computed by a greedy heuristic or a small optimisation model. The paper does not define "MIP Ant." explicitly; it presumably means this model-based option.
  - **Skill/workload flow in stage 1** (37)–(42): demand per skill and shift vs. nurse supply, with up/downgrading between adjacent skills and uncovered workload. The skill term is weighted by λ_skill ∈ {0.4, 0.6, 0.8, 1.0}.
  - **Stage-2 anticipation** (5.2): each room gets an anonymous nurse skill per shift, Y_rqs^RQS.
- **Integrated variants (5.3).** **I** solves stages 1+2 in one MIP (daily occupancy Y_prd linearised, (52)–(59)) plus the shift-based nurse anticipation (62). **I+** uses the room-and-shift anticipation instead (63)–(69), which gives a much larger model.
- **Selectors (6.1, A.3).** **R** picks a configuration with shallow decision trees on instance features (Figs. A.3/A.4). **P** (3600 s only) runs five 600-s configurations one after another and keeps the best.
- **Time and hardware (6.1).** M and F give 40% of the time to stage 1 and 30% each to stages 2 and 3. I and I+ give 70% to the integrated stage and 30% to NRA. Runs used an AMD EPYC 7763, **4 threads**, 32 GB, Gurobi 12.0.3 and Python 3.13. Other Gurobi settings are not stated.
- **No local search:** there are no moves, acceptance rule, restarts or random seeds.
- **Tuning (A.1).** For each of F, I and I+ the authors ran a full grid of anticipation on/off × MIP anticipation on/off × λ_skill (Table A.10), at both 600 s and 3600 s. The best configuration per model class was chosen by a normalised score (Tables A.11/A.12):
  - 600 s: F = on/off/0.6, I = on/off/0.8, I+ = all anticipation off.
  - 3600 s: F = on/on/0.6, I = on/on/0.6, I+ = off.

## Results (Sec. 6, Tables 7–9, A.13–A.14)
Results cover public i01–i30 and hidden m01–m30, as gaps to the best competition result (600 s) or to the post-competition best-known values (3600 s).
- **600 s, all instances, average/median/worst gap:**
  - M 7.61/4.34/37.34%
  - F 6.25/3.34/31.42%
  - I 4.91/3.63/16.07%
  - I+ 7.86% average, 7 instances unsolved
  - R 3.78/1.73/30.78%
- **Against the finalists on hidden instances (Table 8):** I 4.98% and R 4.48% average gap, vs. SDU-IMADA 1.99%, v777v 3.08%, UGent Mippets 5.43%, ORTEC 7.31% and Twente 21.30%.
- **New best-known solutions:** 10 at 600 s.
- **3600 s, average/median/worst gap:**
  - I 2.31/1.15/9.52% (most robust)
  - P 2.78/0.95/10.50%
  - R 3.23% average, with the most new bests (15)
  - 18 new best-known solutions overall
- **Authors' conclusions (6.2–6.4, 7):** anticipation beats the myopic baseline. How much detail pays off depends on the time budget. Detailed models (I+, MIP-based anticipation) are too expensive at 600 s but help at 3600 s. No single configuration dominates, which is why they use instance-based selection (R) or a portfolio (P).
