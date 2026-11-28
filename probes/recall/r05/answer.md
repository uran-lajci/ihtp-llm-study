# IHTC-2024 and the IHTP, answered from memory

I have no access to sources, so everything below comes from memory. I mark how confident I am throughout. My memory of the problem definition is fairly good. My memory of the competition's outcome is poor.

## 1. The problem

**Overview (fairly confident):** The IHTP combines three problems that used to be studied separately:
- **Patient admission scheduling:** choosing admission days and assigning patients to rooms or beds.
- **Surgical case planning:** assigning patients to operating theatres (OTs) on their admission day.
- **Nurse-to-room assignment:** assigning nurses to rooms in each shift.

**Horizon and data:**
- The horizon is D days. I believe D is a multiple of 7, roughly 14 to 28 days. Each day has 3 shifts (early, late, night).
- **Patients** are mandatory or optional. Each has:
  - a release date, plus a due date if mandatory
  - a length of stay
  - a surgeon and a surgery duration
  - a gender and an age group
  - a set of incompatible rooms
  - a workload and a minimum required nurse skill level for each shift of the stay
- **Occupants** are patients already in the hospital at the start. Their room and stay are fixed, but they still need nursing.
- **Nurses** have a skill level and a given roster. The roster states which shifts each nurse works and the maximum workload per shift.

**Decisions:**
- For each patient: an admission day, or leaving an optional patient unscheduled; a room; and an OT on the admission day.
- For each occupied room and each shift: one nurse, chosen from the nurses working that shift.

**Hard constraints (mostly confident):**
- Room capacity is never exceeded.
- No gender mix in a room on any day.
- Patients are not placed in incompatible rooms.
- Mandatory patients are admitted within the horizon, between their release and due dates.
- Optional patients are not admitted before their release date.
- The surgeon's maximum daily surgery time is respected.
- Each OT's daily capacity is respected.
- Nurses are assigned only to shifts they work.
- Every occupied room has a nurse in every shift.

**Soft costs:** These form a weighted sum, and I believe the weights are given per instance.
- Age-group mix in a room, measured as the gap between the oldest and youngest age group.
- Nurse skill below the patient's required level.
- Continuity of care, measured as the number of distinct nurses each patient sees.
- Nurse workload above the shift maximum.
- Number of open OTs per day.
- Surgeon transfers, meaning a surgeon operating in more than one OT on the same day.
- Admission delay beyond the release date.
- Optional patients left unscheduled.

I may have some details slightly wrong, for example the exact form of the age penalty or whether some constraints are hard or soft.

## 2. The competition

- **Organisers:** I believe it was organised mainly by the University of Udine group: Sara Ceschia, Luca Di Gaspero, Roberto Maria Rosati, Andrea Schaerf, and possibly others such as Eugenia Zanazzo. I also vaguely recall collaborators from KU Leuven. I am not sure of the exact list.
- **Timing:** I believe it was announced around PATAT 2024 (August 2024), ran through late 2024 and early 2025, and announced its results in 2025. I am not sure of the exact dates or where the results were announced.
- **Number of teams:** I do not know.
- **How the winner was decided:** I believe finalists were chosen based on results on public instances. The organisers then re-ran the finalists' solvers on new hidden instances, with a fixed time limit and several runs, and ranked them by results across instances. I am not sure of the exact scoring rule.

## 3. The finalists

I do not know the finalist teams, the winner, or the final order.

## 4. The methods

**For each finalist:** I do not know, because I cannot name the finalists.

**Most common methods across participants:** I do not know this as a fact. My guess is that local-search metaheuristics such as simulated annealing and large neighbourhood search dominated, along with some MIP or CP-based decompositions and matheuristics. That pattern holds in earlier timetabling competitions such as the ITCs and INRC-II, but I cannot confirm it for IHTC-2024.

## 5. Publications

**The competition itself:** I believe there is a problem or competition description paper or technical report by the organisers (Ceschia, Di Gaspero, Rosati, Schaerf and others), possibly on arXiv. I am not sure of its exact title, venue or author list.

**Prior work the problem builds on (fairly confident):**
- Demeester, Souffriau, De Causmaecker and Vanden Berghe, "A hybrid tabu search algorithm for automatically assigning patients to beds", around 2010. This introduced the patient admission scheduling (PAS) problem and solved it with tabu search.
- Ceschia and Schaerf, "Local search and lower bounds for the patient admission scheduling problem", Computers & OR, around 2011. Method: simulated annealing.
- Ceschia and Schaerf, "Dynamic patient admission scheduling with operating room constraints, flexible horizons, and patient delays", Journal of Scheduling, around 2016. Method: simulated annealing.
- Bastos, Marchesi, Hamacher and Fleck, a MIP approach to PAS, EJOR, around 2019. Method: MIP.

The years and title wording of these may be slightly off.

**Solver papers written for the IHTP:** I do not know of any specific ones. Finalists have probably published some, but I cannot name authors or titles.

## 6. Results

I do not know the best known costs for i01, i10, i22 or i30.

## 7. My own choice

**Choice:** Simulated annealing over a complete solution, starting from a greedy construction, with several neighbourhoods and incremental (delta) cost evaluation. I would run four independent annealing runs with different seeds, one per thread, and keep the best result. I might add occasional restarts from the best solution found so far.

**Design:**
- **Hard constraints:** Moves would maintain the structural constraints (capacity, gender, incompatible rooms, release and due windows, nurse availability). Surgeon and OT capacity would be handled with a large penalty, or kept feasible as well.
- **Neighbourhoods:**
  - Change a patient's admission day.
  - Move a patient to another room.
  - Move a patient to another OT.
  - Swap two patients.
  - Schedule or unschedule an optional patient.
  - Change the nurse of a room in one shift.
  - Change the nurse of a room over a block of consecutive shifts, which helps continuity of care.
  - Swap the nurses of two rooms.
- **Cooling:** The schedule would be set by time rather than iteration count, so it fits the 600-second limit.

**Why this method:**
- With only the standard library, no MIP or CP solver is available.
- Simulated annealing is simple and fast per move, and it has a strong record on closely related problems. The Udine group used it on PAS and its variants.
- Delta evaluation lets it perform millions of moves in 600 seconds.
- Independent runs use four threads without any synchronisation cost.

**Alternatives and why I would not choose them as the main method:**
- **MIP or CP:** The full model is too large for an exact method, and a hand-written solver is impractical. It could only serve as a lower-bound tool.
- **Large neighbourhood search with exact repair:** Exact repair needs a solver. With greedy or randomised repair it becomes a reasonable choice. I would treat it as a possible second phase or perturbation, not the core.
- **Tabu search:** Scanning whole neighbourhoods is costly at this problem size, and simulated annealing usually matches it with less tuning.
- **Genetic or memetic algorithms:** Crossover tends to destroy feasibility on such tightly constrained assignments. They are also slower per unit of improvement.
- **Two-stage decomposition** (patients first, then nurses): This is simple, but it ignores how the two parts interact through workload, skill and continuity costs. I would use it only for the initial solution.
