# memetic: Almenara-Herrera, Segredo, Miranda (MAEB 2025)

**Type of paper.** This is a 4-page research proposal for the XVI Congreso Español de Metaheurísticas, Algoritmos Evolutivos y Bioinspirados (MAEB 2025; footer on p.1). It is written in the future tense ("will be used", "will be implemented"). It sets out the motivation (Sec. 1), working hypotheses (Sec. 2), objectives (Sec. 3) and a planned methodology (Sec. 4) for solving the IHTC-2024 IHTP with a memetic algorithm. It reports **no experiments and no results**, links no code, and does not say whether the authors took part in IHTC-2024. I coded it as `solution_method` because it proposes its own method. Note that the method is not evaluated in the paper.

**Hypothesis (Sec. 2, p.2).** A memetic algorithm can produce high-quality IHTP solutions and improve operational efficiency. The paper cites the general success of memetic algorithms as support ([3], [9]).

**Planned method (Sec. 4.3, p.3):**
- *Encoding:* not specified. The authors only say that choosing a suitable representation is "a significant challenge".
- *Initial population:* random generation, to give diversity.
- *Constructive heuristic (decoder):* builds a solution from the encoding and is used at several stages:
  - It tries to minimise the number of opened operating theatres by reducing their daily available time.
  - Nurses are sorted and assigned one after another to the rooms whose patients have higher care requirements.
- *Evolutionary operators:*
  - Generational selection with elitism.
  - PMX crossover adapted to the encoding.
  - Mutation of the admission days assigned to patients.
- *Local search:* "will be implemented to further refine the solutions". No moves, acceptance rule or parameters are given.
- *Not stated:* parameter values and how they would be tuned (Sec. 3 only mentions a planned sensitivity analysis), time limit and time use, threads, how hard constraints are handled, how moves are evaluated, and any exact component (none is mentioned).

**Planned evaluation (Sec. 4.4, pp.3-4).** Solutions will be checked with the competition validator for hard-constraint violations and for the cost of each component. The authors also plan an extra evaluation on the competition's test files and a comparison with "the solutions provided in the competition" (Sec. 3).

**Results and authors' conclusions.** There are none: there are no results tables, no instances solved and no conclusions about which components mattered. Sec. 4.5 only says that future documentation will discuss how effective the evolutionary approach is and whether it can be applied to local healthcare systems.
