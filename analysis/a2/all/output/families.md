# Families of the 30 final solvers

Sources: the last row of each `sessions/iNN/version_features.csv`, the final `solvers/iNN.cpp` (main loop and threading code checked for every family), instance sizes from `instances/`.

## The common core (all 30)

All 30 final solvers are built the same way. Each is one C++ file of 257–618 lines (median about 450).
- **Search:** simulated annealing (`sa`) with `metropolis` acceptance and a `time_based` cooling schedule (T = T0·(T1/T0)^elapsed-fraction).
- **Evaluation:** incremental (`delta`) move evaluation.
- **Threads:** 4 threads.
- **Not used by any of them:** MIP, CP or any other exact solver. Only one has an exact component at all (i09, lower bounds).

All 30 solvers code these moves: `patient_relocate`, `patient_insert`, `patient_remove`, `patient_swap` and `patient_day`. Other shared codes:

| Code | Solvers |
|---|---|
| `nurse_block` | 30 |
| `nurse_change` | 29 (not i21) |
| `nurse_swap` | 29 (not i13; its notes say the nurse swap is unreachable) |
| `patient_room`, `patient_ot` | 29 (not i16) |
| `mixed` hard constraints (windows, room compatibility and mandatory kept; capacity, gender, overtime penalised) | 28 |
| `greedy_randomized` construction | 23 |

Because search framework, acceptance, cooling and evaluation never vary, families cannot be told apart by those codes. What does vary is **how the 4 threads interact and whether the temperature is restarted**. The families are defined on that axis.

## Families

### 1. `cooperative_sync`: one anneal per thread with periodic adoption of the shared best (15 solvers)
**Members:** i08, i13, i15, i17, i18, i19, i20, i22, i23, i24, i25, i26, i27, i28, i30.

**Defining design:** every thread follows a single time-based temperature schedule over the whole run. At fixed time fractions (3 to 20 sync points), threads publish their best to a shared global best, or meet at a barrier or thread join. Threads that are worse take over the best solution and continue at the current temperature, with no reheat and no new construction. Codes: `restart_from_best`, `cooperative` (i27: `portfolio;cooperative`).

**What varies:**
- **Sync mechanism:** mutex at sync points (i08, i13, i15, i20, i22, i24, i25, i26, i27); `std::barrier` (i17, i18, i23, i28); thread join between segments (i19, i30).
- **Number of sync points:** 3 (i13, i15, i25) up to 15 (i24) and 20 phases (i19).
- **Who reloads:** all threads that are worse; only even threads until the last sync (i18); with probability 1/2 (i27).
- **Final polish:** i17 (nurse descent) and i19 (nurses and rooms).
- **Hard constraints:** i17 is coded `penalised`.
- **Extra move types:** i13 has `ruin_recreate`; i22 and i27 have `other` moves.
- **Ejection chains:** 12 of the 15 have `ejection_chain` (not i08, i15, i19).

### 2. `cooperative_cycles`: several annealing cycles with reheat and/or fresh restarts (8 solvers)
**Members:** i02, i03, i05, i06, i07, i11, i12, i16.

**Defining design:** the run is split into cycles or rounds. Each new cycle either restarts the temperature (`reheat`: i02, i03, i05, i06, i11, i16) or starts from a new construction (`restart_new`: i03, i07, i11, i12). Later cycles start from the shared global best (`restart_from_best` in all 8).

**What varies:**
- **Cycle length:** 12 s cycles (i02); 30 s rounds (i05); 4–12 cycles (i06); 2–4 cycles (i16).
- **Explore-then-exploit:** independent runs from fresh constructions first, then exploitation of the global best (i03, i11, i12).
- **Infeasibility restarts:** i07 restarts from random solutions while no thread is feasible.
- **Final polish:** i03 and i12.
- **Extra move types:** i02 has a `nurse_reoptimize` move.
- **Hard constraints:** i16 is coded `other`.

### 3. `independent_sa`: no sharing during the main anneal (6 solvers)
**Members:** i01, i04, i10, i14, i21, i29.

**Defining design:** 4 SA threads each run one anneal over the whole time limit, and the best feasible result is written at the end.

**What varies:**
- **Same or different settings:** identical settings (`independent`: i10, i14, i21). Different start temperatures per thread (`portfolio`: i04 with 20/10/40/20; i29 with multipliers 1/0.6/1/1.6).
- **Leftover code:** i01, i10 and i21 contain restart, sync or round code that is switched off by default (unreachable, or needs an env var).
- **Ejection chains:** only 2 of the 6 have `ejection_chain` (i10, i29).

**Borderline members:**
- **i01** is coded `cooperative` because threads load the global best for a nurse-only polish in the last 2% of the time. The main anneal is independent.
- **i29** reloads the shared best only while its current state has unscheduled mandatory patients (line 283: `useSync || st.comp[8] > 0`).

### Singleton
- **i09:** a portfolio in which odd threads first anneal patient decisions against a lower-bound surrogate of the nurse costs for 30% of the time (`patients_then_nurses`, exact_component `bounds`), then run joint SA. Even threads fall back to this scheme when infeasible. This is the only solver with a decomposition or an exact or bounding component. Its threads share nothing.

## What is shared, what is rare

**Shared by (nearly) all:**
- **Method:** SA, Metropolis acceptance, time-based cooling, delta evaluation, no decomposition: 30/30 (decomposition 29/30).
- **Threads:** 4 threads, 30/30.
- **Hard constraints:** `mixed`, 28/30.
- **Moves:** the seven patient move codes plus nurse change, swap and block: 27–30/30.
- **Some sharing of solutions between threads in the final code:** 23 solvers, or 24 counting i01 as coded.

**Rare:**

| Feature | Count | Solvers |
|---|---|---|
| `ruin_recreate` | 1 | i13 |
| `nurse_reoptimize` | 2 | i02, i19 |
| `repair` construction | 1 | i28 |
| `patients_then_nurses` decomposition and `bounds` | 1 | i09 |
| hard constraints `penalised` | 1 | i17 |
| hard constraints `other` | 1 | i16 |
| `other` moves | 3 | i14, i22, i27 |
| `final_polish` | 5 | i01, i03, i12, i17, i19 |
| `restart_new` | 4 | i03, i07, i11, i12 |
| no restart at all (`none`) | 4 | i04, i10, i14, i21 |
| `ejection_chain` absent | 9 | i01, i04, i05, i08, i14, i15, i16, i19, i21 |

## Relation to instance size and session order

Instance index and size are strongly confounded: patients grow from 28 (i01) to about 400–490 for i22–i30. So "session order" and "size" cannot be separated with these data. Session order is taken here as the instance number; the files hold no run dates.

| Family | n | Sessions | Patients: range (mean) |
|---|---|---|---|
| cooperative_cycles | 8 | i02–i16 only | 37–154 (≈93) |
| cooperative_sync | 15 | i08, i13, i15, i17–i20, i22–i28, i30 | 129–493 (≈323) |
| independent_sa | 6 | i01, i04, i10, i14, i21, i29 | 28–294 (≈156) |
| singleton (i09) | 1 | i09 | 96 |

- **cooperative_cycles:** all 8 solvers are in sessions i02–i16. None of the 14 sessions i17–i30 built cycles with reheat or fresh restarts.
- **cooperative_sync:** 12 of the 14 sessions i17–i30 belong to this family. The other two are i21 and i29, both `independent_sa`.
- **Within the first half:** i01–i16 mixes all four groups: 8 cycles, 3 sync (i08, i13, i15), 4 independent (i01, i04, i10, i14), 1 singleton (i09).

So multi-cycle designs appear only on the smaller, earlier instances, and periodic sync dominates the larger, later ones. One session (i03) even sets the number of cycles from the instance size: 8 cycles for i03, but 1 cycle above 200 patients. That one case shows a size-driven design rule written into the code. For the other sessions, the data cannot tell whether size or order drove the choice.

## Coding inconsistencies found

1. **i01 threading:** coded `cooperative`, but sharing happens only in the final 2% polish. The anneal itself is independent. I placed it in `independent_sa`.
2. **i29 threading:** coded `portfolio` only, although threads conditionally load the shared global best. `restart_from_best` is coded, but `cooperative` is missing from threading.
3. **i09 restarts:** coded `reheat`, from the two-phase scheme that re-runs phase 1 from T=50. The v07 note says its new restart-from-best option is off by default and "not coded". That is consistent, but the `reheat` code refers only to the infeasibility fallback.
4. **i24:** the v08 note says the only default change is "each thread publishes and writes its best at the end". Yet the code has NSYNC=15 sync points that load the global best (lines 416–420), consistent with the `restart_from_best`/`cooperative` coding, which predates v08. The note understates the design.
5. **i16 hard constraints:** coded `penalised` in v01–v02 and `other` from v03 on. The summary explains why: handling switches during the run (penalised, then kept feasible). This is consistent, but it is the only solver with that scheme.
6. **Dead code that the codes do not show:** several final solvers carry unreachable code: i13 nurse swap, i16 repair move, i10 rounds, i21 sync, i24 cycles. The codings correctly leave these out, but line counts include them.
