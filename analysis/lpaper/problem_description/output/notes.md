# problem_description — notes

**Paper.** S. Ceschia, R. M. Rosati, A. Schaerf, P. Smet, G. Vanden Berghe, E. Zanazzo, "The Integrated Healthcare Timetabling Competition 2024 — Problem description and rules —", Proceedings of PATAT 2024, pp. 52–65. Written by the competition organisers (University of Udine, KU Leuven).

**Type: `competition`.** The paper defines the problem and the rules of IHTC-2024. It **proposes no solution method and reports no computational results**, so `method.csv` contains only the header row. It mentions no team or rank, and it links no solver code.

## Content
- **Motivation (Sec. 1, pp. 52–53).** The IHTP extends Brandt et al.'s integrated patient-to-room and nurse-to-patient problem by adding surgical case planning. This makes it a "level 3" integration in Rachuba et al.'s classification.
- **Decisions (Sec. 2.2, p. 55).** The solver chooses:
  - an admission day for each patient, or postponement for optional patients;
  - one room for each patient's whole stay (no transfers);
  - one nurse for each occupied room in each shift;
  - one operating theatre (OT) for each admitted patient on the admission day, which is also the surgery day. Surgery order is not modelled.
- **Constraints (Sec. 2.3, pp. 55–56).**
  - Hard: H1 no gender mix; H2 compatible rooms; H3 surgeon overtime; H4 OT overtime; H5 mandatory patients must be admitted; H6 admission window (release date to due date).
  - Soft, with instance-specific weights: S1 age-group spread; S2 minimum nurse skill level; S3 continuity of care (number of distinct nurses); S4 nurse maximum workload; S5 open OTs; S6 surgeon transfers between OTs; S7 admission delay; S8 unscheduled optional patients.
- **Boundary data (Sec. 2.4, p. 57).** Occupants have a fixed room and admission. They count for room-related constraints but not for OT load. No penalties are counted after the end of the horizon.
- **Datasets and validator (Sec. 3, pp. 57–58).**
  - Public dataset: i01–i30, with 2–4 weeks and about 50–500 patients.
  - test01–test05 come with example solutions.
  - A hidden dataset from the same generator is used for the final evaluation.
  - Instances and solutions are JSON files (format in Appendix A, pp. 62–65).
  - A C++ validator is provided.
- **Rules (Sec. 4, pp. 58–61).**
  - Any language is allowed. Third-party software must be open source or have a free academic licence.
  - Runs are limited to 10 min wall time and up to 4 threads.
  - Results must be reproducible with a seed.
  - Participants submit solutions for i01–i30 plus a description of their method. Five finalists are chosen by mean rank over the public instances. A sixth is added if all five use licensed software, so that an open-source solver is included.
  - Finalists are rerun on the hidden instances, 10 trials with random seeds each, on an AMD Ryzen Threadripper PRO 3975WX running Ubuntu 22.4.
  - Ranking is by mean rank, as in INRC-I/II and ITC-2007. Infeasible or missing solutions get the last rank, and ties get average ranks.
- **Dates and prizes (Secs. 4.1 and 4.3).** The competition starts on 1 Sep 2024 and solutions are due 1 Mar 2025. Finalists are notified on 1 Apr 2025 and winners are announced at EURO 2025 in Leeds. Prizes are €1100, €700 and €400, plus €200 for the best open-source finalist.

## Results and conclusions
The paper reports no results and draws no conclusions about solution methods; that is not stated or not applicable.
