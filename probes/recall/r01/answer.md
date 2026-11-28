# IHTC-2024 / IHTP: answers from memory

## 1. The problem

**Decisions.** The IHTP combines three problems that are usually treated separately: patient admission scheduling, surgical case planning and nurse-to-room assignment. As I recall, the decisions are:
- **Admission day** for each patient. Patients are either *mandatory*, meaning they must be admitted between a release day and a due day within the horizon, or *optional*, meaning they may be left unscheduled.
- **Room** for each admitted patient, held for the whole length of stay without transfers.
- **Operating theater** on the admission day. The patient's surgeon is fixed in the input.
- **Nurse for each room in each shift.** I believe there are three shifts per day (early, late, night). Nurses have fixed working shifts, a skill level and a maximum workload per shift.

Patients already in the hospital at the start (occupants) have fixed rooms but still need nurses. The horizon is a few weeks, a multiple of 7 days. I am not sure of the exact lengths.

**Hard constraints (my best recollection):**
- No gender mix in a room on any day.
- Patient–room compatibility, since some rooms are incompatible for some patients.
- Room capacity.
- Surgeon maximum surgery time per day.
- Operating theater capacity per day.
- All mandatory patients must be admitted.
- Admission must fall within the patient's release/due window.
- Every occupied room must have a nurse in every shift, and the nurse must be working that shift.

**Soft cost terms**, weighted per instance with weights given in the instance file:
- Age-group mix in rooms (difference between the oldest and youngest age group).
- Nurse skill below the skill level required by a patient in a shift.
- Continuity of care: the number of distinct nurses who care for a patient.
- Nurse workload above the nurse's maximum.
- Number of open operating theaters per day.
- Surgeon transfers: a surgeon working in more than one theater on the same day.
- Patient admission delay beyond the release day.
- Unscheduled optional patients.

I am fairly confident about the overall structure. I am less sure that this list is exactly complete and named as in the official specification.

## 2. The competition

- **Organisers:** I believe the organisers were the University of Udine group, including Sara Ceschia, Luca Di Gaspero, Roberto Maria Rosati and Andrea Schaerf. There may have been additional co-organisers, and I am not sure of the full list.
- **Timing:** I think it was launched in 2024 (around the time of PATAT 2024) and ran into early 2025, with final results announced in 2025. I am not certain of the exact dates.
- **Number of teams:** I do not know.
- **How the winner was decided:** I believe there were public instances (i01–i30) followed by hidden or late-released test instances, run under a time limit. Teams were ranked by solution cost, probably using rank aggregation over instances, and infeasible solutions were heavily penalised or excluded. I am not sure of the exact ranking formula or the computational limits.

## 3. The finalists

I do not know the finalist teams, the winner or the final order.

## 4. The methods

- **Per finalist:** I do not know, since I cannot name the finalists.
- **Most common among participants:** I do not know this as a fact. Based on similar timetabling competitions such as ITC and INRC, I would expect mostly metaheuristic local search (simulated annealing, tabu search), some MIP/CP-based matheuristics or large neighbourhood search, and decomposition approaches. This is an expectation, not knowledge of the actual IHTC-2024 field.

## 5. Publications

- **Problem/competition specification:** I believe there is a problem description and competition report by the organisers, probably on arXiv and/or the competition website, around 2024–2025. I am not sure of the exact title, author list or venue.
- **Background works the problem builds on** (I am fairly confident these exist):
  - Demeester, Souffriau, De Causmaecker, Vanden Berghe, "A hybrid tabu search algorithm for automatically assigning patients to beds", *Artificial Intelligence in Medicine*, 2010. This introduced the original patient admission scheduling problem and solved it with hybrid tabu search.
  - Ceschia & Schaerf, "Local search and lower bounds for the patient admission scheduling problem", *Computers & Operations Research*, 2011. Method: simulated annealing plus lower bounds.
  - Ceschia & Schaerf, "Dynamic patient admission scheduling with operating room constraints, flexible horizons, and patient delays", *Journal of Scheduling*, 2016. Method: simulated annealing.
- **Solver papers by competitors:** I do not know any specific ones with confidence.

## 6. Results

I do not know the best known costs for i01, i10, i22 or i30.

## 7. My own choice

**Choice: simulated annealing over a penalty-based local search, with multiple neighbourhoods and incremental (delta) cost evaluation.**

The design would be:
- **Representation:** for each patient, an admission day (or "unscheduled"), a room and a theater; for each room, shift and day, a nurse. Hard-constraint violations are included in the cost with a large, possibly adaptive, weight. The search may then pass through infeasible states, which helps with tight gender, capacity and theater constraints.
- **Initial solution:** a greedy construction that admits mandatory patients first, earliest-feasible and tightest-window first. Optional patients are inserted afterwards where possible, and nurses are assigned greedily by skill and load.
- **Moves:**
  - change a patient's day, room or theater, or several together;
  - swap two patients' rooms or days;
  - insert or remove an optional patient;
  - change the nurse of a room-shift;
  - swap nurses between rooms in a shift;
  - a compound move that relocates a patient and repairs the affected nurse assignments.
- **Delta evaluation:** maintain per-room-day occupancy, gender and age counts, per-surgeon and per-theater-day load, per-nurse-shift workload, and per-patient nurse sets. With these, each move is evaluated in O(stay length) or better. This matters most, because SA needs millions of evaluations in 600 seconds.
- **Use of four threads:** run independent SA runs with different seeds and parameters, sharing the best solution periodically. Alternatively, run a few short tuning runs, then intensify. Both are easy with `std::thread`.
- **Reasons for the choice:**
  - It needs no external solver, which suits standard-library-only C++.
  - It handles weighted soft constraints naturally.
  - It has a strong track record on closely related problems, including the Udine group's patient admission work and many ITC/INRC winners.
  - Its parameters are few and tunable on the 30 public instances.

**Alternatives considered:**
- **MIP or CP (exact, or as LNS subproblem solvers):** strong for subproblems, but with only the standard library I would have to write my own solver. Full models are also likely too large to solve in 600 seconds.
- **LNS with a hand-written repair** (greedy or small exact enumeration): a good complement. I might add it as a perturbation step inside the SA, but it is more engineering work than plain SA.
- **Tabu search:** viable, but it needs full or sampled neighbourhood scans, which are expensive given the large combined neighbourhood. SA's random sampling scales better here.
- **Genetic or memetic algorithms:** crossover rarely preserves the structure of feasible schedules, and population management costs time. Within 600 seconds I expect them to lose to a well-tuned single-trajectory method.
- **Full decomposition** (patients first, then nurses): simpler, but it ignores the interaction through skill, workload and continuity costs. I would use it only for the initial solution, then optimise everything jointly.
