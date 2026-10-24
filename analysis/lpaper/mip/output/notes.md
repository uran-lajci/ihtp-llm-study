# mip — Rappos, Varani, Robert-Nicoud, "A MIP approach for solving the integrated healthcare timetable problem"

SSRN preprint (abstract 5768120), "Preprint submitted to Elsevier", not peer reviewed; 5 pages. No year is given in the text (references go up to 2025). The authors entered IHTC-2024 ("our final competition entry", p. 4), but the paper gives no team name or final rank. No code link.

## Model (Sec. 2, pp. 1–3)
- One MIP for the whole IHTP. Decision variables (Table 1): A[p,d,r] (admission day and room), A[p,postpone] (optional patient not admitted), B[n,r,s] (nurse to room and shift), D[p,ot,d] (theatre). Auxiliary variables: C, C' (patient/occupant–nurse, continuity of care), E (open theatre), F (room gender), G, H[p,n,D,d] (patient admitted on D seen by nurse n on day d), J (excess nurse workload, continuous), K/L (surgeon–theatre use and transfers), M/N (age groups present and maximum age difference).
- H1–H8 are linear constraints with big-M N = number of patients incl. occupants. H2 and H6 hold by construction because variables are created only for compatible rooms and days. S1–S8 are weighted linear terms. The age-group trick: M_i ≥ M_{i−1}+M_{i+1}−1 forces intermediate groups to 1, so N[r,d] ≥ Σ M equals the maximum age difference.
- The authors chose to have no direct nurse–patient variable (only A and B), because it gave the smallest MIP (Sec. 4).

## Implementation (Sec. 3, pp. 3–4)
- **Preprocessing:** before building the model, an iterative reduction removes admission days that are outside the window or where the surgeon has zero time, and removes incompatible rooms. When this fixes a patient, it updates surgeon time, room capacity and room gender, and that can remove options for other patients. Room gender and age variables are fixed where occupants are present.
- **Solver:** Gurobi. The code is in Java; a C++ port performed almost identically because most of the time is spent in Gurobi.
- **Competition limits:** 4 threads and 10 min. MIP setup and finding a first feasible solution take much of that time. The H variables are the main cause of model size.
- **Final algorithm: three sequential MIPs.**
  1. The full model without S2, S3 and S4, so no H, J, C or C' variables are created. All hard constraints are included, so the result is feasible. Runs about 290 s.
  2. Admission days are fixed to the step 1 solution and the full model (all objectives) is solved, warm-started from step 1. About 150 s.
  3. The nurse-to-shift assignment is fixed to the step 2 solution and the full model is solved again. About 150 s. About 10 s is left for cleanup.
- **Why this works:** fixing any one of patient–day, patient–room or nurse–shifts lets H be replaced by A or B.
- **Time split:** chosen by calibration ("roughly half" for step 1). Step 1 gives good solutions fast; steps 2 and 3 can fail to improve on large instances. The competition requires one strategy for all instances.
- **Tested but not adopted:**
  - A simplified H*[p,n,d] in which the per-day workload and skill of a patient are replaced by one value (min, max, median or mode). The mode was best, but this was still too slow for large instances.
  - Fixing patient–room assignments, or other combinations of fixes per step.
  - More than three MIPs: too little time per run.
  - The order above "gave the best performance on average".
- **Not part of the method:** there are no local-search moves, no acceptance rule and no restarts. Thread settings for Gurobi beyond the 4-thread limit are not stated.

## Results (Table 2, p. 5)
- One score per instance for i01–i30, compared with the best competition solution (not necessarily from the same team).
- Selected scores (ours vs best):

| Instance | Score | Best | Gap |
|---|---|---|---|
| i01 | 3941 | 3842 | 2.5% |
| i06 | 10681 | 10671 | 0.1% |
| i11 | 25975 | 25938 | 0.1% |
| i27 | 73103 | 51828 | 29.1% |

- Half the instances are within 9.1%, and five are within 1%. The 10 worst are 13.5–29.1% above the best, mostly the large instances (i17, i19, i21–i23, i26, i27, i30 are 17–29%).
- The number of runs, the machine and any final-instance results are not stated.

## Authors' conclusions (pp. 4–5)
- Time-limited MIP is the main bottleneck. Many simplifications cost little in quality.
- The A/B formulation without nurse–patient variables gave the smallest MIP.
- "Perhaps approximation heuristics are better suited than exact methods for large instances when the computation time is limited."
