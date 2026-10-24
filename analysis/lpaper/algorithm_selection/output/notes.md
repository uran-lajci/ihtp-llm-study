# algorithm_selection — Limni, Benadder, Mısır (2026), SSRN preprint

**Type: `context`.** The paper does not propose an IHTP solver. It applies offline per-instance **automated algorithm selection (AS)** to the 5 IHTC-2024 finalists (v777v, SDU-IMADA, Twente, ORTEC, UGent Mippets) and analyses the instance space. The authors say it gets the best overall performance "without actually designing any IHTP solver" (p.16). All performance data come from IHTC 2024 [7]: the 30 hidden instances m01–m30, 10 runs per solver (p.15). The paper describes no new runs. So `method.csv` has only its header. Construction, moves, search, acceptance, time limit and threads do not apply to the paper's own work, and the paper does not describe the finalists' internals. The authors did not take part in the competition. No code link is given.

## Method (Sections 4.1–4.3, pp.10–15)
- **Feature sets** (Sec. 4.1, Tables 3–6). FS1 has the 10 raw counts from [7]: days, patients, mandatory patients, occupants, age groups, skill levels, surgeons, OTs, rooms, nurses. FS2 has 34 features: FS1 plus gender fractions, avg incompatible rooms, operational averages and capacities, `demand_to_ot_ratio`, `demand_to_surgeon_ratio` and the 8 soft-constraint weights. FS3 has 26: FS2 without the weights. FS4 has 17: FS1 plus workload/skill/staffing ratios, `surgeon_load_ratio`, `ot_utilization` and `total_weight`. FS5 has 41: the union of all sets.
- **AS** (Alg. 2, Sec. 4.3). Random Forest regressors predict each solver's **rank**, not its cost. The solver with the lowest predicted rank is chosen. RF settings are n_estimators=400, max_depth=15, min_samples_leaf=5, max_features=0.5 (scikit-learn). They were set "after a few trials, without a thorough hyper-parameter optimization phase" (p.15). Evaluation uses leave-one-out cross-validation over the 30 instances. This gives models AS1–AS5, one per feature set, trained on scenario S1 (average of 10-run ranks, which is the competition ranking). Ties get average ranks (p.21).
- **Instance-space analysis** (Alg. 1, Sec. 4.2/5.1). Instances are compared by the Kendall-tau distance between their solver rank vectors, d=(1−τ)/2. Average-linkage hierarchical clustering cut at 0.45 gives 4 clusters (Tables 7–8). The paper also shows a t-SNE map, and a PCA of FS1 in which the clusters overlap. An RF classifier (defaults, 100 trees) on FS5 predicts the cluster labels, and SHAP ranks the features. LDA projections of the top-N features are scored with silhouette.

## Main results (Sec. 5, pp.15–27)
- The per-instance best solvers differ. On S1/S2 the virtual best solver (VBS) picks v777v 9 times, SDU 11, Twente 5, ORTEC 4 and UGent 1 (Fig. 3). On best-of-10 (S3) the counts are 12/12/3/0/3 (Fig. 4).
- Top SHAP features (Table 10): `demand_to_surgeon_ratio` (0.0397), `demand_to_ot_ratio` (0.0297), `avg_workload_per_occupant`, `weight_3` and `weight_0`. Raw counts rank low, except `n_age_groups` at rank 7. Silhouette rises from 0.233 with the top 7 features to 0.357 with the top 8 and 0.402 with the top 10 (p.21).
- **Mean ranks on S1** (Table 9, ranks 1–11): AS3 = AS5 = 4.98, AS2 = 5.12, SDU = 5.80 (the single best solver, SBS), v777v 5.97, AS1 6.75, AS4 6.80, Twente 7.30, ORTEC 7.42, UGent 8.45, VBS 2.43.
- **Mean of the 10-run average costs** (Table 13): AS3 and AS5 23402.98, AS2 23404.94, SDU 23721.76, VBS 23281.94.
- **Mean best-of-10 costs** (Table 14): AS3 and AS5 23272.40, AS2 23275.07, SDU 23533.80, VBS 23165.10.
- No AS model ever selects ORTEC or UGent (Fig. 9).
- Wilcoxon tests (Figs. 13–14): AS2, AS3 and AS5 are significantly better than all finalists except v777v. The VBS is significantly better than everything.

## Authors' conclusions (Sec. 6, pp.27–28)
- Derived bottleneck features matter more than raw instance size. The key ones are surgical capacity tightness (SCP) and nurse workload (NRA).
- The three AS models built on the richer feature sets (FS2, FS3, FS5) beat all five finalists and close part of the gap between the SBS and the VBS.
- The authors expect more instances to improve AS further.
- Future work: synthetic instances, a larger and tuned portfolio, and feature-free AS.

## Inconsistencies
- Fig. 9's caption says "30 public IHTC instances", but the text says the data are the hidden instances m01–m30.
