# IHTC-2024 / IHTP: answers from memory

Before the details: I am fairly confident about the problem structure in item 1 and the general background. I am much less sure about the competition logistics. I have no reliable memory of the finalists, their methods or the best known results.

---

## 1. The problem

The IHTP combines three hospital planning problems that were previously studied separately:
- patient admission scheduling with patient-to-room assignment,
- assignment of patients to operating theatres (surgical case planning), and
- assignment of nurses to rooms.

**Decisions**
- **Admission day:** for each patient, the day of admission within the horizon. Patients are either *mandatory* (they must be admitted within the horizon) or *optional* (they may be postponed beyond the horizon).
- **Room:** for each admitted patient, a room for the whole length of stay. Transfers are not allowed.
- **Operating theatre:** for each admitted patient, an OT on the admission day, since surgery happens on the day of admission.
- **Nurses:** for each room, day and shift (I believe three shifts: early, late, night), the nurse who covers the room. The nurse must be on duty in that shift.

There are also *occupants*: patients already in the hospital at the start of the horizon. Their stays are fixed, but they still count for room capacity, gender, age and nurse workload.

**Hard constraints (as I recall them)**
- Mandatory patients must be admitted within the horizon.
- The admission day must lie between the patient's release day and due day (the due day applies to mandatory patients).
- Room capacity must not be exceeded on any day.
- No gender mix in a room on any day.
- Patient–room compatibility: some rooms are incompatible with some patients.
- Surgeon capacity: a surgeon's maximum surgery time per day must not be exceeded.
- OT capacity: an OT's available time per day must not be exceeded.
- Nurse coverage: every occupied room in every shift must have a nurse, and the nurse must work that shift.

**Soft cost terms (a weighted sum with instance-specific weights)**
- Age-group mix in rooms: the difference between the oldest and youngest age group in a room on a day.
- Skill-level mismatch: the patient's required skill level in a shift exceeds the nurse's skill level.
- Continuity of care: the number of distinct nurses who attend a patient during the stay.
- Excess nurse workload: the workload in a shift exceeds the nurse's maximum load.
- Open operating theatres: the number of OT-days that are used.
- Surgeon transfer: a surgeon operates in more than one OT on the same day.
- Admission delay: the number of days between release day and admission day.
- Unscheduled optional patients: optional patients who are not admitted in the horizon.

I am reasonably confident about this list. The exact names and some details of the definitions may be slightly off.

## 2. The competition

- **Organisers:** I believe the competition was organised by the optimisation group at the University of Udine (Andrea Schaerf, Sara Ceschia, Luca Di Gaspero and co-workers), possibly with colleagues from other institutions such as KU Leuven. I am not certain of the full list.
- **Dates:** It ran during 2024, with the final phase or results in late 2024 or early 2025, linked to the PATAT community. I am not sure of the exact dates.
- **Number of teams:** I do not know.
- **How the winner was decided:** I believe it worked like earlier timetabling competitions. Finalists were chosen on the public instances. Their solvers were then run several times, with a time limit, on hidden instances, and teams were ranked by aggregated (average) rank across those runs. I am not sure of the exact scoring details.

## 3. The finalists

I do not know the names of the finalist teams, the winner or the final order.

## 4. The methods

- **Methods per finalist:** I do not know, because I cannot name the finalists.
- **Most common kinds of method:** I am not sure. Based on the organisers' earlier work and similar competitions, I would *expect* that most teams used:
  - simulated annealing or other multi-neighbourhood local search,
  - large neighbourhood search, and
  - hybrids with MIP or CP-SAT.

  This is an expectation, not a memory of actual results.

## 5. Publications

**Problem and competition**
- I believe a competition description paper exists by the Udine organisers (Ceschia, Di Gaspero, Schaerf and others), possibly titled along the lines of *"The Integrated Healthcare Timetabling Competition 2024"*. It may be on arXiv. I am not sure of the exact title, the author list or the venue. It defines the problem; it does not propose a solver method.

**Background works the problem builds on (more confident)**
- P. Demeester, W. Souffriau, P. De Causmaecker, G. Vanden Berghe, *"A hybrid tabu search algorithm for automatically assigning patients to beds"*, Artificial Intelligence in Medicine, 2010. This is the original patient admission scheduling problem, solved with tabu search.
- S. Ceschia, A. Schaerf, *"Local search and lower bounds for the patient admission scheduling problem"*, Computers & Operations Research, 2011. Simulated annealing plus lower bounds.
- S. Ceschia, A. Schaerf, *"Modeling and solving the dynamic patient admission scheduling problem under uncertainty"*, AI in Medicine, 2012. Local search.
- S. Ceschia, A. Schaerf, *"Dynamic patient admission scheduling with operating room constraints, flexible horizons, and patient delays"*, Journal of Scheduling, 2016. Simulated annealing.
- There is also work by the Udine group on integrated patient-to-room and nurse-to-patient assignment, using simulated annealing. I do not remember the exact title, year or authors.

**Solver papers for the IHTP itself:** I do not know of any specific ones.

## 6. Results

I do not know the best known costs for i01, i10, i22 or i30.

## 7. My own choice

**Choice:** simulated annealing over a multi-neighbourhood local search, with full delta evaluation. Hard constraints would be handled by a two-step approach:
1. Build a feasible start greedily.
2. Keep it feasible, or penalise residual violations with a large adaptive weight.

**Why this choice**
- It fits the constraints well: only the standard library, no MIP or CP solver, 600 seconds and four threads.
- SA with good neighbourhoods and fast incremental cost evaluation can perform millions of moves per second on problems of this kind.
- The organisers' own successful work on the component problems used SA, which suggests the landscape suits it.

**Neighbourhoods I would use**
- Change a patient's admission day, carrying the room and OT along and repairing them.
- Change a patient's room.
- Swap the rooms of two patients.
- Change a patient's OT.
- Insert or remove an optional patient.
- Change the nurse for a given room, day and shift.
- Swap nurses between rooms within a shift.

The nurse layer could also be improved separately and more intensively, because it is almost independent once the patient schedule is fixed.

**Use of the four threads**
- Independent SA runs with different seeds and parameters, with occasional restarts from the best solution found so far.
- This is simpler and more robust than parallelising a single run.

**Alternatives I considered and why I would not choose them**
- **MIP or CP models:** without an external solver these are not available, and writing my own competitive branch-and-bound is not realistic. Even with a solver, the full integrated model is large because of the time-indexed rooms, nurse shifts and continuity terms.
- **LNS with exact repair:** this is strong in principle, but it needs a good subproblem solver, which brings back the same problem. LNS with greedy or randomised repair is a reasonable addition, perhaps as a perturbation step inside SA, but not the core method.
- **Tabu search:** this is viable, but each iteration must scan the neighbourhood, which is costly with large compound neighbourhoods. It also has more design parameters (tenure, aspiration) and usually no clear advantage over SA here.
- **Genetic or memetic algorithms:** crossover is awkward for strongly coupled assignments. A memetic algorithm would mostly spend its time in the embedded local search anyway, so it adds complexity for little gain within 600 seconds.
- **Pure constructive heuristics:** useful only for the initial solution.
