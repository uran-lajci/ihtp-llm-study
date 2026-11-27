# Session g01: how the solver was developed

**(a) How the agent used the references.** In its first minute the agent read `reference/scores.csv` with Python:
- For each instance it found the best reference solver by mean cost.
- For each solver it computed a geometric-mean ratio to those per-instance bests.
- i22 came out strongest: ratio 1.002, worst case 1.01, feasible on all 30 instances.
- It compared the top solvers instance by instance (i22, i24, i25, i18, i17, i19, i23, i09). It then read i22.cpp in full and the header comments of the other solvers.

At minute 0.6 it copied i22 as the base. v01 is byte-identical to i22.cpp. Later it looked into specific solvers:
- i17's moves and its final nurse descent (min 21.7).
- i18's handling of hard constraints and its moves (min 74).

The closing summary credits these ideas to other solvers: day swaps that keep rooms (i18/i24), the nurse continuity-copy move (i24), the best-room move (i17/i25) and the polish (i17). I confirmed the i24 and i17 (nurse descent) parts in the code. The i18/i24 and i17/i25 credits are stated only.

**(b) First commit (v01, min 0.9).** This is i22 unchanged:
- **Method:** 4-thread simulated annealing.
- **Cooling:** temperature from 200 down to 0.5, set by elapsed time.
- **Moves:** smart relocation, closing an OT-day, ejection insert, random day/room/OT changes and unscheduling, swaps, and five kinds of nurse move.
- **Hard constraints:** penalised (HW=1000; HMAND=20000 per unscheduled mandatory patient).
- **Construction:** none; the search starts from an empty schedule with random nurses.
- **Threading:** threads adopt the shared best at 40/60/80/90% of the run.

**(c) Evolution.**
- **v02 (23.7):** reads the number of shift types from the instance; adds per-day lists, the nurse continuity-copy move, the keep-room day swap, per-thread temperature multipliers and a fallback for infeasible output.
- **v03 (67.0):** adds the best-room move (limited to 6 sampled rooms after it slowed the search, min 49.8), an optional best-of-k reinsertion (off by default) and the final polish. Turns the temperature portfolio off again after a 4-thread test on 6 instances.
- **v04 (68.4):** makes the sync schedule configurable and adds input guards.
- **v05–v10 (81–89):** speed work only: faster insert/remove, a read-only `insertDelta` used by every single-patient move and by the polish, and no `exp()` call for hopeless deltas.
- **v11 (134.4):** robustness, after one i28 run ended infeasible. Adds a from-scratch feasibility check before saving a best, a reset for threads stuck infeasible, and a preference for ejecting optional patients, with 15 reinsertion tries for mandatory ones.
- **v12 (141.1):** adds a second-level ejection that removes only optional patients (prompted by i20).
- **v13 (149.3):** 8 sync points between 25% and 92% of the run.
- **v14:** limits threads to 4.
- **v15 (197.8):** raises the ejection share (MVR=110).
- **v16:** README only; the source is identical to v15.

**(d) Working pattern.**
- **Main test:** `eval.sh`, which runs 4 single-thread jobs in parallel: 60 s on all 30 instances (or a 10-instance subset), mostly seed 1, some seed 2. Each result is validated and summarised as a geometric-mean ratio to the best reference mean.
- **4-thread tests:** 90 s on six instances (i04, i08, i13, i16, i22, i27) for threading and sync settings.
- **Parameters:** tried mostly through environment variables (TS, TE, PM, NSYNC, SYNCHALF, MVR, BRP, EJB) rather than by editing and reverting code. Rejected settings stayed in the code with neutral defaults.
- **Speed commits:** made after iteration counts on 10 s runs and a DBG delta-mismatch check, without a quality run.
- **Commits in general:** usually preceded by one short validator run.
- **Measured progress:** the 60 s single-thread geo ratio was 1.0256 (base), 1.0248 (v1), 1.0157 (v18 build), and 1.0155 with MVR=110 against 1.0196 with MVR=100 on the same build (min 195).
- **600 s runs:** only on i22, i16 and i29, near the end.

**(e) Unusual points.**
- The agent's own binary tags (v1…v20) do not match the commit numbering here.
- Commit v02 bundled the temperature portfolio before it was tested; v03 removed it.
- The v13 sync default (8 points) was itself never tested; the agent tested 4, 10 and 20 points.
- There are long waiting stretches (for example min 89–108) spent polling queued runs.
- The EJB best-of-k reinsertion exists but is off by default (EJB=1), and I found no evidence it was evaluated.
- Some test results are only partly visible in the shortened log, for example the SYNCHALF result. For those I relied on the agent's closing summary.
