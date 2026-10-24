# Published IHTP methods vs. the 30 agent-written solvers

Sources: `literature/*/paper.csv` and `method.csv`, `llm/families.md`, `llm/development.md`, `llm/version_features.csv`, `llm/solvers/*.cpp`. Counts come from `output/ingredients.csv`. Feature checks are in `output/distinctive.csv`.

## Papers in the comparison
15 of the 21 papers are included: 14 `solution_method` papers and 1 `bounds` paper (`nurse_reoptimization`). The other 6 are excluded: 3 are competition papers (`competition`, `competition_insights`, `problem_description`) and 3 are context papers (`algorithm_selection`, `healthplanify`, `thesis_digital_twins_es`). `memetic` is included, but it is an unevaluated proposal, so most of its fields are `unknown`.

## What the published methods share and where they differ
The published methods fall into two camps of about equal size.
- **Exact or matheuristic (8 papers).** `anticipatory_mip`, `mip`, `multi_stage_ilp`, `two_phase_matheuristic`, `model_driven_case_study`, `model_driven_milp` and `hybrid` use Gurobi. `nurse_reoptimization` uses CP-SAT. Most of them decompose the problem as patients first, then nurses (`anticipatory_mip`, `multi_stage_ilp`, `two_phase_matheuristic`, `hybrid`, `nurse_reoptimization`; `mip` fixes variable groups in sequential MIPs), keep hard constraints as model constraints and leave the parallelism to the solver.
- **Local search (6 papers).** `multi_neighborhood_sa`, `thesis_sa`, `lexicographic_ls`, `parallel_cp_sa`, `hyper_heuristic` and `hybrid` (its nurse stage) use SA with Metropolis acceptance. `thesis_metaheuristics_es` is an ACO with VNS/ILS. `memetic` is evolutionary.
- **Common neighbourhood.** The SA papers share a core set of moves: change day, room or theatre, relocate, insert or remove an optional patient, swap patients, and change a nurse.
- **Where the SA papers differ:**
  - Cooling: geometric in 4 papers (`multi_neighborhood_sa`/`thesis_sa` use a cut-off schedule with T0=842.2 and alpha=0.988; `parallel_cp_sa`; `hybrid`). Time-based in 2: a linear decrease of two lexicographic temperatures in `lexicographic_ls`, and 1-t/T in `hyper_heuristic`.
  - Hard constraints: `mixed` in 3 papers, `kept_feasible` in the others.
  - Threads: single (`thesis_sa`), independent replicates (`multi_neighborhood_sa`), an offline-selected portfolio (`lexicographic_ls`), or cooperative (`parallel_cp_sa` with CP threads, `hyper_heuristic` with a solution pool, `hybrid` with pipeline stages).
- **Strongest results.** The paper notes show that the strongest results come from both camps: the organisers' MNSA, SDU-IMADA's lexicographic SA/ILS (2nd), and Twente's MIP/CP/SA hybrid (3rd).

## What the agent used
All 30 final solvers are 4-thread SA with Metropolis acceptance, time-based exponential cooling T0·(T1/T0)^fraction, and delta evaluation. None uses an exact solver. This matches the published local-search camp in every coded field except cooling:
- **Search and evaluation:** `sa` 30/30, `metropolis` 30, `delta` 30.
- **Patient moves:** `patient_day`, `patient_relocate`, `patient_swap`, `patient_insert` and `patient_remove` in all 30 solvers, plus `patient_room` and `patient_ot` in 29.
- **Nurse moves:** `nurse_change` 29 and `nurse_swap` 29. `nurse_block` is in all 30 solvers, but only one paper (`thesis_metaheuristics_es`) has it.
- **Other:** `ejection_chain` 21, `final_polish` 5, `restart_from_best` 24, `reheat` 7, `cooperative` threads 24, portfolio 4.
- **Hard constraints:** 28 solvers penalise capacity, gender and overtime while keeping windows, compatibility and mandatory admission. `multi_neighborhood_sa` and `thesis_sa` use the same split.
- **Smaller analogues** (partial, see `distinctive.csv`):
  - A "replace" move like KPO in `lexicographic_ls` (i10, i12, i14, i20, i27).
  - An OT-closing move, which `lexicographic_ls` uses as an ILS perturbation (i14, i22, i27).
  - Ruin & recreate of a room-day, close to ReorganizeDay in `thesis_metaheuristics_es` (i13).
  - Greedy nurse-only polishing with patients fixed (i01, i17, i19), a heuristic counterpart of the exact nurse re-optimisation in `hybrid` and `nurse_reoptimization`.

## Published ingredients the agent never used
- **Exact components of any kind:** MIP, CP, DP, exact construction, and solver-internal parallelism. Gurobi, OR-Tools and MiniZinc never appear.
- **Other search frameworks:** ILS, VNS/VND, hill climbing as the main search, hyper-heuristics, evolutionary search and ACO. Also improving-only acceptance and perturbation restarts.
- **Geometric or cut-off cooling** (0 solvers in any version).
- **Lexicographic evaluation** with two temperatures.
- **Domain preprocessing:** cutoff days where delay costs more than postponement, artificial due dates, gender/capacity domain reduction.
- **Tuning:** irace or offline portfolio selection.
- **Single-thread runs and full or validator-based evaluation.**
- **Decomposition** by time or with nurses as a separate sub-procedure. Only i09 decomposes at all.

## Agent ingredients with no published counterpart
- **Restarts and hard-constraint handling.** No included paper uses `restart_new` (4 solvers: i03, i07, i11, i12) or a fully `penalised` scheme (i17; i16 in early versions). i16's switch from penalised to kept-feasible during the run has no published counterpart either.
- **Cooling.** The exponential time-based schedule (T0·(T1/T0)^fraction, 30/30) differs from both published time-based schedules (linear, and 1-t/T).
- **Thread sharing.** Synchronising threads to a shared best at fixed time fractions or barriers (cooperative_sync, 15 solvers) and fixed-length reheat cycles from the global best (cooperative_cycles, 8) are not described in any paper:
  - `hyper_heuristic` shares a pool every iteration.
  - `parallel_cp_sa` reheats on stagnation and restarts from CP solutions.
- **Specific moves.** Several moves appear only in the agent's code: an ejection move that inserts a patient and ejects up to 3 conflicting patients, a patient-centric nurse block (i01, i12: one nurse on all shifts of a patient's stay; the nearest published move is PromoteContinuity in `thesis_metaheuristics_es`, which is part of a final polish), and a nurse block swap over ±5 days (i22).
- **i09's anticipation of nurse costs.** i09 anneals the patient decisions against a lower-bound surrogate for continuity-of-care cost: `computeLB()`, i09.cpp l.395–403, computed greedily from nurse availability. It does this before the joint SA. The idea (anticipating nurse cost in the patient stage with a per-(patient, admission day) bound) resembles `hybrid`'s beta_care and `anticipatory_mip`'s anticipation, but the bound is computed and used differently: greedily instead of by MIP, continuity only, and inside SA.

## Is there evidence of recall?
No. I found nothing that reproduces a design specific to one paper.
- **Same general design, different specifics.** The closest paper overall is `multi_neighborhood_sa`/`thesis_sa` (SA with the same move set, `mixed` hard constraints with the same split, and delta evaluation). But none of its specific elements appear:
  - the cut-off schedule;
  - T0=842.2, Tf=0.248, alpha=0.988 or lambda=0.170;
  - the move rates 0.308/0.288/0.141/0.096/0.167;
  - the cutoff-day preprocessing.

  A grep of all 30 solvers finds none of these values. The shared elements are the generic ones the rules exclude, and the hard-constraint split follows from which constraints are easy to enforce in move generation.
- **No paper-specific parameters elsewhere.** No solver contains the parameters of `parallel_cp_sa` (1.2569, 0.9999999, nni=100000), of `hybrid` (ln 2, 0.999), or of `lexicographic_ls` (T_H 80/41, portfolio durations 530/410 s, 20 perturbations).
- **Partial analogues only.** The partial analogues (KPO-like replace, OT closing, i09's care-cost bound, nurse polish) each match one element, with different mechanics or parameters.
- **Development history.** `development.md` shows the same SA template in every session's v01, written within minutes. Moves were then added one at a time in later commits (for example `ejection_chain` in 18 sessions). I found no step that adopts a paper's whole design at once.

The overlap is therefore consistent with general SA practice for timetabling, not with recall of a specific publication.

*Notes on the tables.*
- In `ingredients.csv`, `moves=other` for the 7 pure MIP papers means "no neighbourhood moves", following their `method.csv` notes. For the agent it means real extra moves: OT merge or closing in i14, i22 and i27.
- `n_llm_any_version` counts sessions in which a code appears in at least one version. It explains, for example, `restarts=none` 29 vs 4 final, and `threading=independent` 29 vs 3 final.
- `unknown` rows come only from `memetic`.
