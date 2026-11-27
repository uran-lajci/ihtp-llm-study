# Codebook

Use exactly these codes. Fields marked *several* take one or more codes separated by `;` (for example `patient_day;patient_swap`). Use `other` only when no code fits, and then say what it is in the `notes` column.

## Method features

### `construction` (several)

How the first (initial) solution is built.

| Code | Meaning |
|---|---|
| `greedy` | deterministic greedy insertion of patients (any order rule) |
| `greedy_randomized` | greedy with random choices or random order |
| `random` | random assignment |
| `empty` | starts with no optional patient scheduled (only what is required) |
| `exact` | built by an exact model (MIP, CP, ...) |
| `repair` | an explicit repair phase that removes violations after construction |
| `none` | no separate construction; the search starts from a trivial state |
| `other` | anything else |
| `unknown` | not stated in the paper (papers only; added 24 Oct 2026 after the paper sessions had run) |

### `moves` (several)

Neighbourhood moves (local search operators) used during the search.

| Code | Meaning |
|---|---|
| `patient_day` | change a patient's admission day |
| `patient_room` | change a patient's room |
| `patient_ot` | change a patient's operating theatre |
| `patient_relocate` | change day, room and/or theatre of one patient jointly |
| `patient_swap` | exchange (parts of) the assignments of two patients |
| `patient_insert` | schedule an unscheduled (optional) patient |
| `patient_remove` | unschedule an optional patient |
| `ejection_chain` | insert a patient by moving or removing others (kick, chain) |
| `ruin_recreate` | remove several patients and reinsert them (large neighbourhood) |
| `nurse_change` | change the nurse of one room and shift |
| `nurse_swap` | exchange nurses between two room-shift slots or two rooms |
| `nurse_block` | assign one nurse to a block of shifts (a patient's stay, consecutive shifts of a room) |
| `nurse_reoptimize` | reassign nurses for a whole day, shift or room exactly or greedily |
| `other` | anything else |
| `unknown` | not stated in the paper (papers only; added 24 Oct 2026 after the paper sessions had run) |

### `search` (several)

Search framework(s). Several codes when the method combines frameworks (for example 'mip;sa').

| Code | Meaning |
|---|---|
| `sa` | simulated annealing |
| `late_acceptance` | late acceptance hill climbing |
| `threshold_accepting` | threshold accepting or great deluge |
| `hill_climbing` | descent that accepts only improving or equal moves |
| `tabu` | tabu search |
| `ils` | iterated local search with perturbation |
| `vns` | variable neighbourhood search or descent |
| `lns` | large neighbourhood search (ruin and recreate as the main loop) |
| `evolutionary` | genetic, memetic or other population method |
| `hyper_heuristic` | a selection or generation hyper-heuristic over low-level heuristics |
| `mip` | mixed-integer or integer linear programming |
| `cp` | constraint programming |
| `other` | anything else |
| `unknown` | not stated in the paper (papers only; added 24 Oct 2026 after the paper sessions had run) |

### `acceptance`

Main acceptance rule of the local search.

| Code | Meaning |
|---|---|
| `metropolis` | accept worse with probability exp(-delta/T) |
| `threshold` | accept worse up to a threshold or level |
| `late_acceptance` | compare with the cost L iterations ago |
| `improving_only` | accept only improving (or equal) moves |
| `not_applicable` | no local search acceptance (for example a pure exact method) |
| `other` | anything else |
| `unknown` | not stated in the paper (papers only; added 24 Oct 2026 after the paper sessions had run) |

### `cooling`

How the temperature or threshold changes over the run.

| Code | Meaning |
|---|---|
| `geometric` | multiplied by a constant factor |
| `time_based` | set from the elapsed fraction of the time limit |
| `linear` | decreased linearly per iteration |
| `adaptive` | adjusted from acceptance rates or progress |
| `constant` | fixed |
| `not_applicable` | no temperature or threshold |
| `other` | anything else |
| `unknown` | not stated in the paper (papers only; added 24 Oct 2026 after the paper sessions had run) |

### `restarts` (several)

Mechanisms that restart or diversify the search.

| Code | Meaning |
|---|---|
| `none` | a single run without restarts |
| `reheat` | temperature raised again during the run |
| `restart_from_best` | search restarts from the best solution found (own or shared) |
| `restart_new` | search restarts from a new initial solution |
| `perturbation` | explicit random perturbation of the current solution |
| `final_polish` | a separate intensification phase at the end |
| `other` | anything else |
| `unknown` | not stated in the paper (papers only; added 24 Oct 2026 after the paper sessions had run) |

### `hard_constraints`

How the hard constraints are handled during the search.

| Code | Meaning |
|---|---|
| `kept_feasible` | moves that would violate a hard constraint are never applied |
| `penalised` | violations allowed with a penalty in the objective |
| `mixed` | some hard constraints kept, others penalised |
| `other` | anything else |
| `unknown` | not stated in the paper (papers only; added 24 Oct 2026 after the paper sessions had run) |

### `evaluation`

How the cost of a move is computed.

| Code | Meaning |
|---|---|
| `delta` | incremental: only the parts that change are recomputed |
| `partial` | incremental for some cost components, full recomputation for others |
| `full` | the whole solution is re-evaluated |
| `not_applicable` | no move evaluation (for example a pure exact method) |
| `unknown` | not stated in the paper (papers only; added 24 Oct 2026 after the paper sessions had run) |

### `threading` (several)

Use of parallel threads. Several codes when they combine (for example threads with different settings that also share solutions: 'portfolio;cooperative'). Changed from one code to several on 24 Oct 2026, after all analysis sessions had run.

| Code | Meaning |
|---|---|
| `single` | one thread |
| `independent` | several threads run independent searches; the best is kept at the end |
| `cooperative` | threads share solutions or information during the run |
| `portfolio` | threads run different algorithms or parameter settings |
| `parallel_solver` | parallelism only inside an external solver (for example a MIP solver) |
| `other` | anything else |
| `unknown` | not stated in the paper (papers only; added 24 Oct 2026 after the paper sessions had run) |

### `decomposition` (several)

Whether the problem is split into parts that are solved separately.

| Code | Meaning |
|---|---|
| `none` | the whole problem is searched jointly |
| `patients_then_nurses` | patients (admission, room, theatre) first, nurses afterwards |
| `nurses_separate` | nurse assignment solved by a separate sub-procedure inside the search |
| `by_time` | split by days or time windows |
| `other` | anything else |
| `unknown` | not stated in the paper (papers only; added 24 Oct 2026 after the paper sessions had run) |

### `exact_component` (several)

Exact or mathematical-programming components.

| Code | Meaning |
|---|---|
| `none` | none |
| `mip` | MIP or ILP model |
| `cp` | constraint programming model |
| `dp` | dynamic programming |
| `matching` | assignment, matching or flow algorithm |
| `bounds` | lower bounds computed to guide or evaluate |
| `other` | anything else |
| `unknown` | not stated in the paper (papers only; added 24 Oct 2026 after the paper sessions had run) |

## Change labels (several)

Labels for one change between versions or one uncommitted attempt. A change can have several labels.

| Code | Meaning |
|---|---|
| `new_move` | adds a neighbourhood move |
| `remove_move` | removes or disables a move |
| `move_selection` | changes how moves are chosen (probabilities, shares, order) |
| `search_parameters` | changes temperatures, iteration counts, thresholds or similar parameters |
| `acceptance` | changes the acceptance rule or the search framework |
| `restart_reheat` | adds or changes restarts, reheats, perturbation or a final polish |
| `construction` | changes how the initial solution is built |
| `penalty_weights` | changes the penalty weights of hard-constraint violations |
| `objective_model` | changes how a cost component is computed or modelled |
| `speed` | makes evaluation or moves faster (data structures, delta evaluation) |
| `threading` | changes the use of threads |
| `time_management` | changes how the time limit is used (stopping margin, phase lengths) |
| `bug_fix` | fixes a bug (wrong cost, crash, infeasible output) |
| `robustness` | guards for unusual instances (empty windows, missing resources) |
| `refactor` | restructures code without changing behaviour |
| `io` | changes reading the instance or writing the solution |
| `other` | anything else |

## Agent assessment

What the agent itself concluded about a change, from its test runs, messages and actions.

| Code | Meaning |
|---|---|
| `improved` | the agent judged the change better and kept it |
| `no_effect` | the agent judged it neutral |
| `worse` | the agent judged it worse |
| `kept_untested` | committed without a comparison |
| `unknown` | no evidence of the agent's judgement |

## Paper types

Kind of publication (literature step L).

| Code | Meaning |
|---|---|
| `solution_method` | proposes and evaluates a method that solves IHTP instances |
| `competition` | describes the competition, its problem or its results |
| `bounds` | computes bounds or improved solutions with an exact method for some instances |
| `context` | related tool, case study or analysis without a solution method of its own |

## Output files

CSV files with a header row, comma-separated, fields with commas or line breaks in double quotes.

- `version_features.csv`: `instance`, `version`, `lines`, `construction`, `moves`, `search`, `acceptance`, `cooling`, `restarts`, `hard_constraints`, `evaluation`, `threading`, `decomposition`, `exact_component`, `notes`
- `changes.csv`: `instance`, `change_id`, `kind`, `from_version`, `to_version`, `minute`, `labels`, `description`, `agent_reason`, `agent_assessment`, `agent_evidence`
- `paper.csv`: `key`, `title`, `authors`, `year`, `venue`, `type`, `team`, `competition_rank`, `code_available`, `results_reported`, `notes`
- `method.csv`: `key`, `construction`, `moves`, `search`, `acceptance`, `cooling`, `restarts`, `hard_constraints`, `evaluation`, `threading`, `decomposition`, `exact_component`, `distinctive_features`, `notes`
