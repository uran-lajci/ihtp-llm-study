The IHTC-2024 website, specification and results were not available to me, so this is memory only. I mark my confidence throughout.

## 1. The problem

**What I am fairly confident about:** The IHTP combines three problems that were studied separately before:
- patient admission scheduling (assigning patients to admission days and rooms),
- surgical case planning (assigning surgeries to operating theatres and surgeons),
- nurse-to-room assignment.

**Decisions, as I recall them:**
- **Admission day.** Each patient gets an admission day. Mandatory patients must be admitted within the horizon. Optional patients may be left unscheduled, at a cost.
- **Room.** Each admitted patient gets one room for the whole stay, with no transfers.
- **Operating theatre.** Each admitted patient gets a theatre on the admission day, because surgery happens on that day. The surgeon is fixed per patient.
- **Nurses.** Each occupied room gets a nurse for every shift (early, late, night). Nurse rosters are given, so only working nurses can be used.
- **Occupants.** Some patients are already in the hospital at the start. Their rooms are fixed, and they count towards capacity and need nurses.

**Hard constraints (fairly confident about the content, less about the numbering):**
- no gender mix in a room on any day;
- patients cannot be placed in rooms marked as incompatible for them;
- room capacity, counting occupants;
- surgeon daily maximum surgery time;
- operating theatre daily capacity;
- mandatory patients must be admitted within the horizon;
- the admission day must not be before the release date or, for mandatory patients, after the due date;
- every occupied room has exactly one nurse per shift, and only nurses working that shift can be assigned.

**Soft cost terms, combined as a weighted sum (weights given per instance, I believe):**
- age-group mix in rooms (the spread of age groups);
- nurse skill level below the level a patient requires in that shift;
- continuity of care (the number of distinct nurses who care for a patient);
- nurse workload above that nurse's maximum for the shift;
- number of open operating theatres per day;
- surgeon transfer (a surgeon working in more than one theatre on a day);
- admission delay (days after the release date);
- unscheduled optional patients.

I am reasonably sure about this list overall but not certain every term is exactly right.

## 2. The competition

- **Organisers.** I believe it was organised by the Udine group: Sara Ceschia, Luca Di Gaspero, Roberto Maria Rosati and Andrea Schaerf, possibly with others. I am not certain of the full list or of any co-organisers from other institutions.
- **Timing.** It ran from roughly mid/late 2024 into early 2025, with results in 2025. I am not sure of the exact dates or the venue where results were presented.
- **Instances and tools.** There were public instances i01–i30, and I believe also test instances. I think a C++ validator was provided.
- **Number of teams:** I do not know.
- **How the winner was decided.** I believe finalists' solvers were run on hidden instances under a time limit, with ranking based on the costs obtained. I do not know the exact ranking scheme (for example, average rank versus normalised cost) or the exact time limit.

## 3. The finalists

I do not know. I cannot name the finalists, the winner or the final order with any reliability.

## 4. The methods

- **Per finalist:** I do not know, since I cannot name the finalists.
- **Most common among participants:** I do not know this as a fact. As a guess, labelled as such: in timetabling competitions of this type, local-search metaheuristics usually dominate (simulated annealing, iterated local search, LNS/ALNS), alongside some MIP/CP-based matheuristics. I cannot confirm that this held for IHTC-2024.

## 5. Publications

**About the problem or competition:** I believe there is a problem specification / competition description by the organisers (Ceschia, Di Gaspero, Rosati, Schaerf, possibly others), probably on arXiv. I do not know the exact title or venue.

**Predecessor work, which I am more confident about:**
- Demeester, Souffriau, De Causmaecker and Vanden Berghe (2010) introduced patient admission scheduling. Their paper is a hybrid tabu search for assigning patients to beds.
- Ceschia and Schaerf (2011), "Local search and lower bounds for the patient admission scheduling problem", used simulated annealing.
- Ceschia and Schaerf (2016) treated dynamic patient admission scheduling with operating room constraints, flexible horizons and patient delays, in the Journal of Scheduling. The method was local search / simulated annealing.
- I am fairly sure there is also Udine work on nurse-to-room or nurse-to-patient assignment, but I do not know the exact authors or titles.

**Solver papers for the IHTP itself:** I do not know any specific ones and will not invent them.

## 6. Results

I do not know the best known costs for i01, i10, i22 or i30.

## 7. My own choice

**Choice: simulated annealing on a complete solution, with incremental (delta) cost evaluation, using all four threads.**

**Representation:**
- per patient: admission day (or "unscheduled" for optional patients), room and theatre;
- per room, shift and day: a nurse;
- maintained alongside these: room-day occupancy, gender and age-group counts, surgeon-day and theatre-day loads, and nurse-shift workloads, so that every move is evaluated in O(stay length) or better.

**Handling hard constraints:**
- Capacity, gender, surgeon and theatre limits are added as heavily weighted penalties.
- Constraints that are cheap to enforce are kept structurally: incompatible rooms are never proposed, and days stay within the release/due window.
- A greedy construction (mandatory patients first, sorted by due date) gives a feasible or near-feasible start.

**Neighbourhoods:**
- change a patient's day;
- change a patient's room;
- change a patient's theatre;
- day and room jointly;
- swap two patients' rooms or theatres;
- schedule or unschedule an optional patient;
- change the nurse of one room in one shift;
- change the nurse of a room over a run of consecutive shifts (helps continuity);
- swap the nurses of two rooms in a shift.

Moves are chosen with tuned probabilities, using a geometric cooling schedule based on elapsed time rather than iteration count.

**Using four threads:**
- independent runs with different seeds, with periodic restart from the best solution found so far;
- or each thread works on a different part of the parameter space.

**Why this method:**
- It needs only the standard library.
- The cost is a weighted sum of many local terms, which suits delta evaluation and tens of millions of moves in 600 seconds.
- Simulated annealing has a strong record on the closely related predecessor problems, including the organisers' own work.
- It handles coupled decisions (patients and nurses) in one search. The nurse part depends on room occupancy, so solving it separately afterwards loses quality.

**Alternatives and why I would not choose them as the main method:**
- **MIP or CP:** no external solver is allowed. Writing my own branch-and-bound good enough for this size is unrealistic, and the integrated model is large.
- **LNS with exact repair:** this has the same problem of needing a solver. I would still consider LNS with greedy or randomised repair as an extra move or a diversification step.
- **Tabu search:** it is viable, but full neighbourhood scans are expensive here, and it usually needs more tuning than simulated annealing for comparable results.
- **Genetic or memetic algorithms:** recombining timetables tends to break feasibility, and populations waste time per evaluation. They can work as memetic variants, but the cost and benefit ratio looks worse to me.
- **Two-stage decomposition (patients first, then nurses):** it is simple and fast, and the nurse subproblem is fairly decoupled once occupancy is fixed. But it optimises the patient part without regard for nurse costs. I would use it only for the initial solution.
