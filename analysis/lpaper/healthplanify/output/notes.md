# healthplanify: Delgado Feliciano (2025), *HealthPlanify: A healthcare timetable visualizer*

**What it is.** A bachelor's thesis (Trabajo de Fin de Grado), Universidad de La Laguna, 16 June 2025, written in Spanish. It presents a web application that lets users visualise, check and interactively edit IHTC-2024 IHTP solutions. It does **not** propose or evaluate a solution method. Coded type: `context`, so `method.csv` contains only the header row. The paper does not say that the author took part in IHTC-2024 and gives no rank. Code: https://github.com/Nestor-DF/HealthPlanify (hyperlink in Ch. 4, p. 13).

**Application (Ch. 4–5).**
- Frontend: React 19, TypeScript, Vite, React Router, Tailwind, MUI, React DnD, Recharts (Sec. 4.1.1, 4.3).
- Views by resource: rooms, nurses, surgeons, operating theatres and patients, navigated by day and shift. Sorting and filters are available (Sec. 5.1).
- Constraint checks: `checkHardConstraints` checks gender mix, room compatibility, room capacity, surgeon overtime, theatre overtime, mandatory patients admitted, admission day and uncovered rooms. `checkSoftConstraintsCost` computes the weighted soft cost (Sec. 5.2, Fig. 5.11–5.12). Violations are shown with colours, icons and per-day charts (S5, S6).
- Editing: drag-and-drop "Patient Scheduler" and "Nurse Scheduler" with live cost recomputation, undo and JSON export (Sec. 5.3).

**Solver component (Sec. 4.4–4.5, Fig. 4.8).**
- Backend: Node.js/Express REST endpoint `/api/solve`. It uses the Node `cluster` module, with one worker process per CPU core, to serve requests in parallel. The thesis does not say this parallelises the heuristic itself.
- The heuristic is chosen with a Strategy pattern: `random` (the default) or `dummy`, a placeholder.
- The "random constructive heuristic" works as follows:
  1. Load the fixed occupants.
  2. Build a pool of all (patient, day, room, theatre) candidates.
  3. Shuffle the candidates of the mandatory patients (lodash `shuffle`/`sample`).
  4. Repeatedly pick the patient with the fewest remaining candidates (Minimum Remaining Values, MRV), then try that patient's candidates in random order until one satisfies the hard constraints. Fix it and prune candidates that are now invalid.
  5. If a mandatory patient has no feasible candidate, the construction fails. A `maxRetries` parameter appears in the code outline, but its value and use are not described.
  6. Do the same with a freshly filtered pool for the optional patients, which are skipped if none of their candidates fits.
  7. Assign nurses completely at random within the instance's possibilities, since all nurse-related constraints are soft.
- Not described: improvement phase, local search, parameter tuning, time limit, exact components.
- If an uploaded file name matches a competition test instance, the API returns a stored solution for it. The thesis does not say where these solutions come from (Sec. 5.1).

**Results.** None reported: no benchmark tables, no instance-level costs and no runtimes. The only numbers come from manual-edit examples on an unnamed solution (Sec. 5.3):
- Starting cost: 3177.
- Delaying patient 06 by one day: 3208, with a surgeon-overtime hard violation.
- Unscheduling patient 06: 3293.
- Moving all patients in rooms r3/r4 from day 13 onwards to unscheduled: 3352, with two hard violations.
- Swapping nurse n03 for n00: 3214.

**Authors' conclusions (Ch. 6–7).** The objectives (visualisation, validation, interactive editing) are judged to have been met. Proposed improvements:
- A better solver. The current random constructive heuristic is "functional"; the author suggests integrating the top IHTC solvers.
- Better visual design.
- Mobile support.

The total effort was about 300 hours (Ch. 8).
