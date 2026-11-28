# IHTC-2024 / IHTP: answers from memory

This is from memory only, with no sources checked. I mark how confident I am throughout.

## 1. The problem

**What I am fairly confident about**

The IHTP combines three problems that are usually solved separately:
- Patient admission scheduling, including assigning patients to rooms.
- Surgical case planning, which means assigning patients to operating theatres (OTs) on given days.
- Nurse-to-room assignment per shift.

The planning horizon is a number of days, a multiple of 7 (I believe 14, 21 or 28). Each day has three shifts: early, late and night.

**Decisions**
- **Admission day of each patient.** Mandatory patients must be admitted within the horizon. Optional patients may be left unscheduled, meaning postponed beyond the horizon.
- **Room for each admitted patient** for the whole length of stay. There is no transfer between rooms. A stay may extend past the end of the horizon.
- **Operating theatre for each admitted patient's surgery.** The surgery takes place on the admission day, and the patient's surgeon is fixed in the data.
- **Nurse for each occupied room in each shift.** Only nurses working that shift can be assigned.

There are also "occupants": patients already in the hospital at the start. Their room and stay are fixed, but they still count for room capacity, gender, nurse load and similar.

**Hard constraints (as I remember them)**
- Room capacity is never exceeded.
- No gender mix: patients of different genders may not share a room on the same day.
- Patient–room compatibility: some patients have incompatible rooms.
- Mandatory patients must be admitted, on a day between their release date and due date. Optional patients cannot be admitted before their release date.
- Surgeon capacity: a surgeon's maximum surgery time per day is respected.
- OT capacity: the total surgery time in each OT per day is respected.
- Nurse availability: nurses are assigned only in shifts they work.
- Every occupied room has a nurse in every shift.

**Soft cost terms (weighted sum; weights are given per instance)**
- **Age-group mix:** the spread of age groups within a room.
- **Skill level:** a nurse's skill below the skill a patient needs in that shift.
- **Continuity of care:** the number of distinct nurses who care for each patient.
- **Excess nurse workload:** workload beyond a nurse's maximum in a shift.
- **Open OTs:** the number of OTs opened per day.
- **Surgeon transfer:** a surgeon operating in more than one OT on the same day.
- **Admission delay:** days between release date and admission.
- **Unscheduled optional patients.**

I am fairly but not completely sure this list of terms is exact. I am also not sure whether some items I listed as hard are formally soft, or the reverse.

## 2. The competition

**Organisers.** I believe it was organised by the University of Udine group, with Sara Ceschia and Andrea Schaerf. I believe the KU Leuven group was involved too, with Greet Vanden Berghe and Pieter Smet. Others may have been involved; I am not sure of the full list.

**Timing.** I believe it ran from about mid-2024, with the final phase or results in 2025. I am not sure of the exact dates or the event where results were announced.

**Number of teams.** I do not know.

**How the winner was decided.** I am unsure here. I believe the format followed the usual PATAT-style approach:
- Teams submitted solutions to public instances, and finalists were selected on that basis.
- The organisers then ran the finalists' solvers themselves on hidden or late instances, with a time limit and several runs.
- Ranking was by average rank per instance.

I cannot confirm the details, such as the time limit or the number of runs.

## 3. The finalists

I do not know the finalist teams, the winner or the final order.

## 4. The methods

**Per finalist:** I do not know, since I could not name the finalists.

**Most common kinds of method among participants:** I do not know for this competition specifically. Timetabling competitions are typically dominated by these approaches, but this is a general prior, not knowledge of IHTC-2024:
- Local-search metaheuristics, especially simulated annealing.
- Large neighbourhood search.
- MIP- or CP-based decompositions and matheuristics.

## 5. Publications

**About the problem and competition**

I believe there is a problem-specification or competition paper by the organisers (Ceschia, Schaerf and co-authors), probably on arXiv or in a PATAT-related venue. I do not reliably know the exact title, author list or venue.

**Earlier work the problem builds on (more confident)**
- **Demeester, Souffriau, De Causmaecker and Vanden Berghe (2010)**, "A hybrid tabu search algorithm for automatically assigning patients to beds", *Artificial Intelligence in Medicine*. This introduced patient admission scheduling and used tabu search.
- **Ceschia and Schaerf (2011)**, "Local search and lower bounds for the patient admission scheduling problem", *Computers & Operations Research*. The method was simulated annealing.
- **Ceschia and Schaerf (2016)**, "Dynamic patient admission scheduling with operating room constraints, flexible horizons, and patient delays", *Journal of Scheduling*. The method was simulated annealing.

**Papers on IHTC solvers:** I do not know any by author and title.

## 6. Results

I do not know the best known costs for any of these instances:

| Instance | Best known cost |
|---|---|
| i01 | I do not know |
| i10 | I do not know |
| i22 | I do not know |
| i30 | I do not know |

## 7. My own choice

**Chosen method: simulated annealing over a multi-neighbourhood local search, with fast incremental (delta) cost evaluation.** I would run four independent SA runs in parallel threads with different seeds and keep the best result. I might add occasional exchange of the best solution between threads, or parallel tempering.

**Design**
- **Constructive start:** greedy placement of mandatory patients first, then optional ones, then nurse assignment.
- **Handling hard constraints:** some are kept feasible by construction, such as room capacity and compatibility. The others, such as gender, OT and surgeon capacity, are penalised with large, adaptive weights.
- **Neighbourhoods:**
  - Change a patient's admission day, which also moves the room and OT if needed.
  - Change a patient's room or OT.
  - Swap two patients.
  - Schedule or unschedule an optional patient.
  - Change the nurse of a room-shift, swap nurses, or reassign a nurse block over several shifts (for continuity of care).
- **Search control:** reheats or restarts, and a temperature schedule tied to the elapsed share of the 600 s.

**Why this choice**
- SA is simple and robust.
- It has a strong track record on exactly this problem family, through Ceschia and Schaerf's earlier patient admission scheduling work.
- It uses the full time budget well.
- It needs nothing beyond the standard library.
- With cheap delta evaluation it can perform millions of moves in 600 s.
- Four threads map naturally onto independent runs.

**Alternatives considered**
- **MIP or CP (exact or decomposed):** with only the standard library I would have to write the solver myself, which is unrealistic. The integrated model is also large.
- **Large neighbourhood search with a home-made repair (greedy or a small DP/branch-and-bound):** this is a serious option. I would treat it as a possible add-on, such as destroy/repair of one day or one room, rather than the core, because building good repair operators takes more work.
- **Tabu search:** viable, but it needs careful tabu attributes across several kinds of decision. SA tends to be easier to tune with such heterogeneous neighbourhoods.
- **Genetic or memetic algorithms:** crossover is awkward with tightly coupled capacity constraints, and the per-generation overhead is high in 600 s. A memetic variant mostly reduces to local search anyway.
- **Full decomposition (fix patients first, then solve nurses):** a good warm start, but the coupling cost terms are lost if the two parts are never re-optimised together. I would therefore use it only for the initial solution.
