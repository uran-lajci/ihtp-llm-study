# Session g07: how the solver was developed

**(a) Use of the reference solvers and the score table.** In the first minute (0.1–0.2 min) the agent read `scores.csv` with Python. For each instance it ranked the solvers by mean cost over 10 seeds, then computed each solver's mean ratio to the best on each instance. i22 had the lowest ratio (1.002; the others had 1.008 or more) and was best on many of the large instances. i25, i17, i18 and i24 led on some small and medium ones (i04, i07, i29 for i25). The agent read i22 in full (0.2 min) and i25 in full (0.7 min). It grepped the temperature and restart settings of i17, i18, i19, i24, i23, i09 and i29 (0.8 min), and read parts of i17 (3.6 min), i24 (4.7 min) and i18 (7.3 min). At 0.3 min it copied i22 unchanged as the base. At 23 min it compiled and ran i25 itself on i04 and i29 to compare against.

**(b) First commit (v01, 0.5 min).** v01 is byte-identical to `reference/solvers/i22.cpp`. It is simulated annealing over patients and nurses with incremental (delta) evaluation. All patients start unscheduled and every room-shift gets a random nurse. Hard violations are penalised at 1000 per unit and 20000 per unscheduled mandatory patient. The moves are drawn out of 100: feasible relocation 15, OT-day closing 2, ejection insertion 5, single-patient day/room/OT/insert/remove 28, swaps 10, nurse moves (change, swap, block, nurse-set swap) 40. Acceptance is Metropolis. The temperature falls from 200 to 0.5 as a function of elapsed time. Four threads share a global best and load it at 40/60/80/90% of the run.

**(c) Evolution.**
- **v02 (13.9 min):** the number of shifts per day is read from the instance, and due days are clamped to the horizon. Per-thread temperature multipliers were added as env hooks but are inactive. A final steepest-descent polish was added: the nurse descent copies i17's "final nurse descent", and the per-patient best relocation over every day, theatre and room is new. The SA stop margin also changed. The only test was one 10 s run on i04, where the polish went from 2001 to 1994.
- **v03 (94.5 min):** this version combined four changes and made them the default:
  - hard violations counted in units with an adaptive weight (start 200, ×1.1 / ÷1.1), copied from i25;
  - a per-thread temperature portfolio (×1/0.25/0.5/0.25);
  - i25's `smartOT`, used for 75% of OT choices;
  - a feasibility-first phase (T = 200 until the thread is first feasible).

  The evidence was single-thread 300 s runs, mostly one or two seeds, on i04, i29, i24 and i26 (for example adaptive weight + smartOT on i04: 1916 vs 1944/1946). Before committing, the agent ran all 30 instances for 25 s on 1 thread and all were feasible.
- **v04 (138.8 min):** portfolio, adaptive weight and smartOT were switched back off (the code stays behind env options). 60 s 4-thread runs showed v03 on average 0.6% worse than the i22 binary (i20 +3.5%). With uniform temperatures but the adaptive weight and smartOT kept, it was 0.3% worse (i16 +2.4%). The feasibility-first phase and the polish stayed. A main-thread loop now writes the best solution to file periodically (temp file + rename).
- **v05 (174.6 min):** only a header comment documenting the design.

After v04 the agent re-tested two of the disabled options on their own, with env options only and nothing committed:
- smartOT, 138.8 min: i20 +2.6%;
- the portfolio, 160 min: i20 +1.6%, i08 +1.0%.

So the final solver is i22's method, plus the feasibility-first phase, the final polish, generic shifts and the safety writes.

**(d) Working pattern.** The agent never edited files with an editor tool. It patched `main.cpp` with Python string replacement or `sed`, and controlled every experimental feature with environment variables (TS/TE, PMS/PME, HWA/HWMIN, SOT, FEAS, TOFF, NTH). Most of the session went into waiting (`sleep` loops) for background job queues (`queue.sh`, `seq.sh`, `waitrun*.sh`):
- until about 95 min: mostly 1-thread runs of 60–300 s, 4 in parallel, seeds 1–2;
- after 95 min: 4-thread runs of 60–120 s with one seed, run one after another and compared as % against the unmodified i22 binary (`ana.py`).

It ran feasibility sweeps over all 30 instances at 25–30 s, 1 thread, at 89–94 and 156–160 min. Only two runs used the full 600 s and 4 threads: i27 gave 49446 (i22 mean 49524) and i04 gave 1914. In its summary the agent says run-to-run noise is about 1% and only consistent losses were acted on. It decided what to keep by mean relative difference against the base over 2–12 instances.

**(e) Unusual points.**
- v03 committed the four changes as defaults on the strength of 1-thread results. They were only checked with 4 threads after the commit and then reverted (v04), so v03 is the only version that differs in method from the final one.
- Binary tags in the log do not match version numbers. "v5" is v03, "vB" is v04, and "base" is the unmodified i22 binary (v01).
- Dead or disabled code from i25 (the adaptive weight and `smartOT`) is still in the final source.
- One planned comparison (jobs13 at 132 min) was overwritten before it ran.
- There is no construction heuristic, and nothing was taken from the other 27 solvers.
- The session ended at about 185 min, with roughly an hour of the four hours unused.
