# competition_insights: Ceschia, Rosati, Schaerf, Smet, Vanden Berghe, Zanazzo (PATAT 2026)

**Type:** `competition`. The paper is written by the IHTC-2024 organisers. It proposes no method of its own, so `method.csv` has only the header row. The paper is 4 pages long (proceedings pp. 441-444). It points to Ceschia et al. (2025), *Operations Research, Data Analytics and Logistics* 45, 200481 [ref. 2] for the full description of the problem, setting and results.

## Content
- **Problem (Sect. 1, p. 1-2):** The IHTP combines Patient Admission Scheduling, Surgical Case Planning and Nurse-to-Room Assignment. The horizon covers several weeks with three shifts per day. The decisions are: admission day or postponement, room per patient, nurses per room and shift, and an operating theatre for each surgery.
- **Timeline (p. 2):** The competition was announced at ECCO, ORAHS and PATAT 2024 and started on 1 Sept 2024. Winners were announced in April 2025, with the award ceremony at EURO 2025 in Leeds.
- **Competition design (Sect. 2, p. 2):**
  - Judging had two stages. Five finalists were chosen by mean rank on the public dataset. The organisers then ran the finalists' algorithms on a hidden dataset with the same hardware and time limits for all.
  - Up to **four threads** were allowed.
  - Commercial solvers with academic licences were allowed.
  - Instances come from a parametric generator with 11 parameters, sampled with a Hammersley point set.
  - There are 30 public instances (30-500 patients, horizon of 2, 3 or 4 weeks) and 30 hidden instances of similar size, including configurations not seen before.
  - A validator was provided.
- **Results (Sect. 3, p. 3):**
  - 32 teams from 16 countries took part.
  - The approaches fall into three groups: mathematical programming with decomposition, CP combined with heuristics, and metaheuristics mostly based on local search. There was a clear trend towards hybrid methods.
  - The abstract (p. 1) says all approaches used some form of decomposition.
  - Table 1 gives the finalists:

    | Rank | Team | Method |
    |---|---|---|
    | 1 | v777v | multi-stage MILP decomposition |
    | 2 | SDU-IMADA | metaheuristics |
    | 3 | Twente | hybrid MILP/CP/metaheuristics |
    | 4 | ORTEC | heuristic, MILP |
    | 5 | UGent Mippets | ILP-based local search, heuristic |

  - SDU-IMADA was best on the public instances. v777v won on the hidden instances.
  - The organisers fitted a linear model to the hidden-set ranks. It shows that the top two methods are better than the others, with no significant difference between those two. Performance depends strongly on the instance.
  - No solution was proven optimal.
- **Data reported:** The paper gives no objective values per instance and no further algorithm details (moves, parameters, time use) for any team.

## Authors' conclusions (Sect. 4, p. 3)
- The IHTC-2024 sets a new benchmark.
- The wide range of approaches and the lack of a dominant method show how hard the problem is.
- Different methods were best on different instances, and optimality was never proven, so further research is needed.
- Future work: add real-world hospital instances to check that the generator produces realistic structures.
