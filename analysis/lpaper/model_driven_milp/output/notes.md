# model_driven_milp: Kratz, Pfau, Zschaler, Kosiol, Schürr: "High-Level Specification of MILP Problems with Class Diagrams and Graph Transformations: A Case Study in Model-Driven Optimisation of the IHTP"
Preprint submitted to Elsevier (SSRN 5768119, not peer reviewed). The year is not printed; 2025 comes from the access dates. Code and specification: https://github.com/Echtzeitsysteme/ihtp-paper-2025-resources (Sec. 4.3.3, fn. 7).

**Type:** solution_method. It is a pure MILP approach, and it also proves optimality for 2 instances. The authors took part in IHTC-2024: their submission was the 3SC variant (Sec. 5, Table 1). The paper gives **no team name and no rank**.

## Method
- **Specification (Sec. 3, App. A).** The IHTP is written as a UML/Ecore metamodel (Fig. 6), OCL invariants for H1–H8, an OCL extension (`min`/`max`) for S1–S8, and domain graph-transformation rules for the decisions. Examples are assignPatientToRoom and extendPatientStay. Admission is only allowed in the first shift of a day, the surgery day equals the admission day, and a patient keeps the same room for the whole stay.
- **Translation to GIPS (Sec. 4).** Each «derived» edge becomes a *virtual node* with an `isSelected` binary. Examples are VirtualShiftToWorkload and VirtualWorkloadToCapacity; an `wasImported` flag marks occupants. *Requires* edges link the virtual nodes (Sec. 4.1).
- **Pre-processing (Sec. 4.2).** Rules are applied exhaustively to create every feasible virtual node, forming "ladders" of shifts and workloads (Fig. 11). Negative application conditions (NACs) and attribute conditions filter out infeasible options. Examples: incompatible rooms, days before the release day, and OT/surgeon days that do not match.
- **MILP generation (Sec. 4.3).** "Selector" rules map each virtual node to an MILP binary. There are three constraint families:
  - H*: domain hard constraints, e.g. H7 room capacity (Listing 7).
  - R*: multiplicities restored after the metamodel was relaxed, e.g. at most one first-workload shift per patient (Listing 8).
  - V*: a selected node implies that the nodes it requires are selected.
- **Objective.** A weighted sum of GIPSL functions, e.g. calculateWaitTime for S7. The weights are stored in a Weight node (Listings 10–11).
- **Solver and pipeline (Fig. 13).** Gurobi solves the whole problem jointly; there is no decomposition. The pipeline is Json2Model → pre-processing → GIPS/Gurobi → post-processing → Model2Json. For speed, pre-processing is a hand-coded Java "static plan", about 41× faster than the generic pattern matcher on i01. Export reads the active virtual nodes directly, also about 41× faster on i01 (Sec. 5.2.1).
- **What the method does not have.** There is no construction heuristic, no local search, no moves and no acceptance or cooling scheme. Everything except the Gurobi run is deterministic, but pattern-match order varies, which gives slightly different MILPs from run to run (Sec. 5.1.1).
- **Parameters.** The only solver parameter reported is Gurobi's no-relaxation heuristic work (NoRelHeurWork): 60 for the 10-min runs and 3600 for the long runs (Sec. 5.1.1, 5.1.2). The paper does not describe any tuning.
- **Threads.** The thread count is not stated. The conclusion only says that the IHTC limits of 10 min and 4 threads are a challenge (Sec. 7).
- **Hardware.** AMD EPYC 7763 64-core with 256 GB RAM, "considerably more" than the competition machine. The 10-min limit covers only the solve, not model building, so the results are not directly comparable to the competition (Sec. 5, fn. 8).
- **Variants (Sec. 5):**
  - 3SC: S5, S7, S8 (the submitted version)
  - 5SC: adds S1, S6
  - 6SC: adds S2
  - 8SC: all eight soft constraints (the full model)
- **Model size.** "Smart" rules shrink the model by a factor of 1.3–2.3 (mean 1.73) compared with "naive" rules (Table 4). Even so, the largest instances have up to about 106M constraints and 39M variables (i24).

## Results (public instances i01–i30 only; no hidden instances)
- **3SC, 3 runs × 10 min (Table 1).**
  - Gurobi proved the 3SC objective optimal for 7 instances in every run, and for i03 (2 of 3 runs) and i11 (1 run).
  - The revised 3SC beats the original competition submission on all but 4 instances, by 42 to 41,195 cost points.
  - Results vary noticeably between runs; e.g. i24 has a standard deviation of about 3,464.
  - Examples of best costs: i01 4,777; i22 82,880.
- **Optimality proofs for the full 8SC model (Sec. 5.1.2, Figs. 14–15).** These runs had no time limit, and the authors say some ran in parallel and shared resources.
  - i01: optimum 3,842. The heuristic reached 3,846 in under 3 h. The optimum was found after about 66 h, and the proof took 36 h more. The text says "total roughly 43 d", which conflicts with its own numbers and with the figure axis (about 370,000 s).
  - i03: optimum 10,490, found after 105 h. The text then gives "1 515 h" of proving and a total of "approximately 6 d", which is also inconsistent.
  - Share of runtime spent only on proving: 34 % for i01, 88 % for i03.
  - The authors believe these are the first proven optima for IHTC instances. They note that other competitors reached the same values within 10 min.
- **Best of all variants, 10 min (Table 2).**
  - 8SC is best on i01–i04 (i01 3,859; i02 1,317; i03 10,555; i04 2,748).
  - 5SC or 6SC is mostly best on mid-size instances, and 3SC or 5SC on large ones (e.g. i26 105,155 with 3SC).
  - With 8SC, a feasible solution is not found within 10 min or 1 h for "a large variety" of instances (Sec. 5.1.2).

## Authors' conclusions (Sec. 5.1.3, 5.2, 7)
- **Nurse constraints.** The nurse soft constraints S2, S3 and S4 inflate the MILP the most. S3 (continuity of care) and S4 (nurse workload) need aggregated workload information and a cross-product of two virtual node types. Dropping them gives the best trade-off: 5SC is judged best overall within 10 min.
- **Smart pre-processing.** The pre-filtering in the graph-transformation rules is what "makes the problem solvable in the first place."
- **Changing the model.** Variants are easy to produce: removing S2–S4 means commenting out 6 lines of OCL.
- **Size of the specification.** The OCL-level specification is 880 LOC; the GIPSL-level artefacts are 1,123 LOC (Table 3).
- **Limitations.** The approach is not competitive in 10 min with 4 threads. Translating the OCL specification into GIPSL is still manual, and the authors plan to automate it.
