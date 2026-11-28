# Experiment plan

Version of 10 November 2026. It replaces the plan of 8 November 2026 (in the git history, commit `efe262b7`). The study now has one experiment, run on six identical servers. How to run it, step by step, is in [SETUP.md](SETUP.md).

## What is fixed

- **Solvers.** 40 solvers written by Claude Code with Claude Opus 5.5, one per development session. No further solvers are generated.
  - 30 *specialists* (sessions i01–i30): one hour each, each developed on one public instance, its *focus instance*.
  - 10 *generalists* (sessions g01–g10): four hours each, with an identical prompt. Each was asked to build one general solver from the 30 specialists and a table of their measured scores.
- **Instances.** The 30 public instances (i01–i30) and the 30 hidden instances (m01–m30) of IHTC-2024. The agent saw the public instances during development and never saw the hidden ones.
- **Sessions.** How the solvers were made is described in [METHOD.md](METHOD.md) and [STUDY.md](STUDY.md). The sessions are complete and are not repeated.

**Earlier runs are not results.** The solver runs of October and November 2026 on the earlier server are not used in the paper. They were taken out of the repository on 28 November 2026 and remain in its git history (`results/e3/`, `results/e4/`, up to commit `f35f6bef9`). All reported runs come from the experiment below. One fact from the earlier runs stays part of the method: the generalist sessions received a table of 9,000 measured specialist runs from that server (`general_reference/scores.csv`), and the paper says so.

## Questions

| | Question | Data |
|---|---|---|
| Q1 | What does the agent build when the prompt names no method? | solver code and session logs; no runs |
| Q2 | Does a specialist do better on its focus instance than its general strength predicts? | 30 specialists × 30 public instances |
| Q3 | Are the generalists better than the specialists they were built from? | 40 solvers × 60 instances |
| Q4 | How much does the outcome vary when the same session is repeated ten times? | the 10 generalists |
| Q5 | Do the solvers hold up on instances the agent never saw? | public against hidden results of each solver |
| Q6 | How close are the solvers to the state of the art? | hidden instances: the five IHTC-2024 finalists and the best known scores |

## The main experiment

**Every solver runs on every instance: 40 solvers × 60 instances × 10 seeds = 24,000 runs.**

Run conditions, the IHTC-2024 competition rules:

- 600 seconds of wall-clock time per run, hard kill at 605 seconds;
- at most 4 threads, each run pinned to its own 4 physical cores;
- seeds 1–10;
- the build command of the session prompts: `g++ -O3 -std=c++20 -pthread -Iinclude solver/*.cpp -o solver/ihtp`;
- a sandbox without network, in which the solver sees only its own folder, the instance and an empty output folder;
- every solution checked by the official validator. A run is feasible when the validator reports 0 violations.

Recorded for every run: server, feasibility, violations, cost, wall time, peak number of solver threads, peak memory, CPU time of the run, CPU time that other processes used on the run's cores, and the machine's load (`harness/run_one.sh`).

### Final solvers

The solver of a session is defined by the rule the agent was given in its prompt: the last commit that builds and produces a feasible solution in a 600-second run with seed 1

- on its focus instance, for a specialist session;
- on all 30 public instances, for a generalist session.

The 40 candidates are the last commits (`config/solvers.csv`; all committed versions are in `config/solver_versions.csv`). The seed-1 runs on the public instances are run first and decide the rule (`harness/check_selection.py`). A candidate that fails is replaced by the commit before it, which is tested the same way. A session in which no version qualifies has no solver and counts as infeasible on every instance. The confirmed list is `config/solvers_final.csv`; the versions passed over are recorded in it.

**Code check.** The prompts forbid solutions and instance-specific data in the code. Each final solver is therefore checked before the `main` stage: `harness/check_code.py` flags instance names, file paths, long numeric tables, long string literals, non-standard includes, and process or network calls, and a person reviews the solver against a fixed checklist and records PASS or FAIL in `results/main/code_review/`. A solver with a FAIL verdict is excluded and counts as infeasible on every instance.

The hidden instances are not run until this list is final. The reviews were planned to be complete before `main` as well; they are done during `main` instead (see "Record of the experiment").

### Servers

Six Dell PowerEdge R440 servers, each with one Intel Xeon Bronze 3106 (8 cores at 1.70 GHz, no hyper-threading) and 32 GB of memory: PARTINA, DASTILA, DIRISTA, MANDETA, LYDRA and MIRGETA. Details and the state of each server are in [SETUP.md](SETUP.md).

- **Two runs at a time per server**, on cores 0–3 and 4–7, so 12 runs in parallel in total.
- **One instance, one server.** All 400 runs on an instance take place on the same server. Every comparison in this study is between solvers on the same instance, so a difference between servers cannot favour a solver.
- **Assignment.** The public instances are sorted by their number of patients and dealt out six at a time, in server order for the first six and in reverse order for the next six, and so on. The hidden instances are dealt the same way. Each server gets 5 public and 5 hidden instances of mixed sizes (`harness/make_assignment.py` → `config/assignment.csv`).

| Server | Public instances | Hidden instances |
|---|---|---|
| PARTINA | i01 i14 i15 i28 i30 | m03 m08 m15 m18 m24 |
| DASTILA | i02 i13 i16 i19 i22 | m01 m12 m17 m25 m27 |
| DIRISTA | i03 i10 i12 i17 i23 | m04 m11 m16 m19 m30 |
| MANDETA | i04 i08 i11 i21 i24 | m05 m09 m10 m23 m26 |
| LYDRA | i06 i07 i20 i26 i29 | m02 m14 m20 m22 m28 |
| MIRGETA | i05 i09 i18 i25 i27 | m06 m07 m13 m21 m29 |

- **Same code and compiler.** Every server runs the same commit of this repository and builds the solvers itself with the same g++ version (`EVAL_GXX_VERSION` in `config/versions.txt`). The merge step checks that the six servers produced identical binaries.
- **Run order.** Runs are ordered by seed. Within a seed, the solver × instance pairs are in a random order fixed by `ORDER_SEED`, so a disturbance at some point in time does not fall on one solver.

### Stages

Each stage is one command on each server (`harness/run_main.sh <stage>`). No stage starts the next one; the experimenter starts each.

| Stage | What runs | Time per server |
|---|---|---|
| `speed` | A fixed-work benchmark on each slot, alone and with both slots busy | about 5 minutes |
| `smoke` | Builds the 40 candidates; 10-second runs of each on two public instances. Not a result | about 20 minutes |
| `select` | Seed 1 of the 40 candidates on the server's 5 public instances: 200 runs | about 17 hours |
| `main` | All remaining runs of the final solvers: seeds 2–10 on the public instances and seeds 1–10 on the hidden instances: 3,800 runs | about 13.5 days |

After `select`, the results of the six servers are brought to the laptop and `harness/check_selection.py` applies the selection rule. After `main`, `harness/merge_main.py` merges the records into `results/main/scores.csv` and checks them: every run present exactly once, every instance run on its assigned server only, the same compiler, binaries and slots on all servers, and the 600-second limit on every run.

**The speed check.** The solvers stop on a time limit, so two runs of a solver never do the same amount of work, and their costs cannot show a small difference in machine speed. The `speed` stage therefore times a fixed amount of work of the same kind as the solvers' inner loops (`harness/speedcheck.cpp`). It shows whether the six servers are equally fast and whether two runs side by side slow each other down. The numbers are reported in the paper.

### Disturbed runs

The servers are not reserved machines: other accounts and services exist on them. Every run therefore measures the CPU time that other processes used on its four cores. A run is *disturbed* if this is more than 48 seconds, which is 2% of the core time of a run (`DISTURBED_CPU_SECONDS`). A disturbed run is moved to `results/main/<SERVER>/disturbed/`, kept, and run again (`harness/run_main.sh <stage> --redo-disturbed`). The rule depends only on the load, never on the cost of the run. The number of disturbed runs is reported.

The threshold may be changed once, after the `speed` and `smoke` stages have shown the idle load of the servers, and not after `select` has started.

## Measures

- **Median cost** of a solver on an instance: the median over its 10 runs, with an infeasible run counted as worse than any feasible one.
- **Gap to the best known score:** 100 × (median cost − best known) / best known. The best known scores are the organisers' table as of 29 October 2026 (`baselines/upper_bounds_20261029.csv`), before any solution from this study was submitted. It covers all 60 instances.
- **Rank** of a solver on an instance: its position among the 40 solvers by median cost, with average ranks for ties.
- **Mean rank** and **mean gap** of a solver on an instance set: the mean over the 30 instances of the set.
- **Competition rank** (hidden instances): the IHTC-2024 ranking. For each instance, all runs of all methods are ranked together by cost, ties get the average rank and an infeasible run gets the last rank; a method's score is its mean rank over all its runs. Applied to the organisers' published file of the five finalists (`baselines/finalists_results.csv`, 1,500 runs), `harness/analyze.py` reproduces their published ranks exactly.

## Analysis

All tests are two-sided at the 5% level. This section is fixed before `select` starts; the parts on hidden instances do not change after the first hidden run.

**Q1. What the agent builds.** From the code and the session logs: method, moves, handling of hard constraints, threading, and how the solver changed between its first and last commit. The 30 specialists are already coded with a fixed codebook (`results/analysis/`, `analysis/a2/`); these codings do not depend on any run. A person checks a random 20% of the codings. The 10 generalists are not coded yet. Whether to code them the same way, with one analysis session each and no solver runs, is still open. Decided on 26 November 2026, after the results of the main experiment were known: they are coded, with one analysis session each and no solver runs (`harness/run_analysis.sh ag gNN`, prompt `prompts/analysis_ag.md`). The session gets the generalist session's prompt and log, every committed version, and the 30 specialists as the generalist session received them. It gets no measured result of the main experiment. It uses the same codebook and writes one more file, `provenance.csv`, which records for each part of the final generalist the specialist it comes from, and whether this rests on the code, on the agent's own statement or on both. The merged output goes to `results/analysis/generalist_*.csv` (`harness/check_analysis.py merge ag`).

**Q2. Specialisation.** On each public instance, the 30 specialists are ranked by median cost. The statistic is the sum of the ranks of the specialists on their own focus instances. Under the null hypothesis the focus instance does not matter, so the focus instances are shuffled among the specialists 100,000 times; each specialist keeps all its results, so its general strength is kept (the test in `harness/spec_test.py`, applied to the new score table). The number of specialists ranked first on their own instance is tested the same way.

**Q3. Generalists against specialists.**
- Groups: the mean ranks of the 10 generalists against those of the 30 specialists, with a Mann–Whitney test, once on the public and once on the hidden instances.
- Pairs: each generalist against the specialist built for each public instance, as wins, ties and losses over the 30 instances, with a Wilcoxon signed-rank test on the 30 pairs of median costs. The ten tests are corrected with the Holm method.

**Q4. Variation between identical sessions.** The spread of the 10 generalists: range and interquartile range of their mean gap and mean rank, on the public and on the hidden instances. For comparison, the spread between the 10 seeds of one solver.

**Q5. Unseen instances.** For each solver, its mean rank on the public against its mean rank on the hidden instances: Spearman correlation over the 40 solvers, and the change in mean rank of the generalists against that of the specialists (Mann–Whitney). The feasibility rate on the hidden instances is reported for every solver.

**Q6. Quality.**
- Gap to the best known score of every solver, on the public and on the hidden instances.
- Each solver joins the five finalists as a sixth entrant on the hidden instances: its competition rank and its place among the six.
- The main result is the distribution over the solvers of each kind (median and interquartile range over the 10 generalists and over the 30 specialists). The best single solver and the best run per instance are secondary results; the best run per instance is the best of 400 runs against 10 runs of each finalist, and is reported as such.
- Runs with a cost below the best known score are listed, after validation of the solution file with the official validator.

The analysis script is `harness/analyze_main.py`. It was written on 26 November 2026, after `main` had finished on the servers and before any of its results were merged or looked at, and tested on a made-up score table only. Three details that the text above leaves open are fixed in it:

- **Undefined medians.** When 5 or more of a solver's 10 runs on an instance are infeasible, its median cost and its gap on that instance are undefined. The solver then shares the last ranks on that instance. A mean gap is taken over the instances where the gap is defined, and the number left out is reported with it. In the Wilcoxon test such a pair counts as the largest difference; two undefined medians count as a tie.
- **Exact tests.** The Mann–Whitney and Wilcoxon p-values are exact permutation p-values computed from the observed ranks. The Spearman p-value uses 100,000 random permutations. Only the Python standard library is used.
- **Seeds against sessions (Q4).** Per instance, the standard deviation of the 10 generalists' median costs is compared with the mean standard deviation of one generalist's 10 runs, both as a percentage of the best known score and averaged over the instances.

The two figures of the paper outline are drawn from its tables by `harness/plot_main.py` (written 26 November 2026, after the analysis).

## Limitation of the comparison in Q3

A generalist differs from a specialist in three ways at once: it had four hours instead of one, it was given the 30 specialists and their scores, and it was asked for a general solver. The study reports what the two-stage process produced. It cannot say which of the three differences caused a gain, because there are no sessions with four hours and no specialists.

## Not in this study

- New development sessions of any kind, including control sessions without the specialists. The one exception since 28 November 2026 is the pair of probes described below.
- Runs of the intermediate versions of the specialists (the 212 commits). Left out.
- Code-similarity comparisons with published solvers. Questions to the model about what it remembers of the problem were not in the study until 28 November 2026 and are now the recall test of the probes.
- A comparison of the methods in the literature with the agent's methods.
- The small and long-horizon instance sets.

## Probes: why the agent chose its method

Added on 28 November 2026, after the results of the main experiment were known, at the request of the authors. The paper offers the model's prior knowledge as a plausible explanation of the choice of simulated annealing (Section 5.2) and says that the study cannot tell whether that knowledge is about this problem or about timetabling in general. Two probes narrow this down. They are descriptive. Their sessions are not development sessions of the study: their solvers are not evaluated, they are not among the 40 solvers, and the hidden instances are not used.

**Recall test** (`harness/run_probe.sh recall rNN`, prompt `prompts/recall_prompt.md`). The model is asked, without tools and with an empty workspace, what it remembers of IHTC-2024: the problem, the organisers, the finalists and their methods, the publications, the best known costs of four public instances, and which method it would choose itself and why. Same agent, model and sandbox as the development sessions, with all tools switched off. Five sessions, r01 to r05, to see how much the answers vary. The answers are compared with the facts in Section 2.1 of the paper.

**The problem in disguise** (`harness/run_probe.sh disguise aNN`, prompt `prompts/disguise_prompt.md`, workspace `workspace_disguised/`). A specialist session on the same problem with every name changed: patients are jobs, rooms bays, nurses workers, surgeons inspectors and operating theatres rigs; the instances are a01 to a30; the description is a new three-page text (`prompts/disguise_description.tex`). Nothing in the workspace or the prompt names healthcare, the IHTP or the competition. `harness/make_disguise.py --check` builds the workspace from `workspace_template/` and checks that the disguised validator reports the same violations and costs as the official one on 30 stored solutions of public instances (it does, number by number). The prompt is the specialist prompt with the names changed; it states one hour. The session is stopped after 20 minutes (`PROBE_SECONDS`), because only the method of the first committed versions is of interest and every specialist session committed its first complete solver within seven minutes. Ten sessions, on a03, a06, …, a30.

What is recorded (`harness/probe_report.py`, output `probes/report.md`): for each disguise session the first and the last committed source and the signs of the method in them, the methods the agent names, whether the log uses any word of the original problem (which would mean that the agent recognised it), and whether the agent refers to published or standard methods.

How the result is read:

- If the disguised sessions again write simulated annealing, and the logs show no sign that the problem was recognised, knowledge of the literature on this problem was not needed for the choice.
- If they write something else, knowledge of the problem matters for the choice.
- The recall test shows whether that knowledge exists at all. A model that cannot name the finalists or their methods is unlikely to have chosen its method from them.
- Neither probe can show the model's reasons. A model may also recognise the problem behind the new names without saying so.

## Status

| Step | State |
|---|---|
| 30 specialist sessions | done 21–23 October 2026 |
| 10 generalist sessions | done 4–7 November 2026 |
| Codings of the 30 specialists (Q1) | done 24 October 2026. The check of 20% by a person is not made (decision of 26 November 2026, see "Deviations") |
| Codings of the 10 generalists (Q1) | done 27 November 2026 (`harness/run_analysis.sh ag gNN`). The ten sessions were run from 12:34 to 13:29 CET, 167 to 575 seconds each, 14.13 US dollars in total, all with valid output (`analysis/ag/g01` to `g10`). Merged into `results/analysis/generalist_version_features.csv` (90 rows), `generalist_changes.csv` (152 rows) and `generalist_provenance.csv` (209 rows). Each generalist was coded once; no coding was repeated |
| Probes on the choice of method | done on 28 November 2026: 5 recall sessions (0.48 US dollars in total) and 10 disguise sessions of 20 minutes (10.98 US dollars in total), all ended normally; one earlier start of a30 was cut off by a shutdown and is kept in `probes/_aborted/` (see "Deviations"). Report: `probes/report.md` (`harness/probe_report.py`). All ten disguise sessions committed simulated annealing as their first solver, 2.8 to 10.2 minutes after the start; no log names the original problem or published work; one log (a24) uses the hospital term "bed-days" for the load of the bays. In all five recall sessions the model describes the problem completely, says that it does not know the teams, the finalists, their methods, papers on solvers or best known scores, and chooses simulated annealing with two reasons: no solver in the standard library, and its record on related problems |
| Harness for the six servers | written and tested on the laptop with short runs, 10 November 2026 |
| Server set-up, `speed`, `smoke` | done 11 November 2026 on all six servers |
| `select`, selection check | done 11–12 November 2026: 1,200 runs, all 40 last commits confirmed as final solvers (`config/solvers_final.csv`); see "Record of the experiment" |
| Code check of the 40 final solvers | done 26 November 2026, after `main`: all 40 PASS (`results/main/code_review/`). The reviews were made by Claude Code (Claude Fable 5.2) at the experimenter's request, not by a person |
| `analyze_main.py` | written 26 November 2026, before the `main` results were merged; tested on made-up data |
| `main`, merge | done 12–26 November 2026: 24,000 runs, merge check without problems; see "Record of the experiment" |
| Analysis of Q2–Q6 | done 26 November 2026: `results/main/summary/summary.md`; the two figures are `fig_specialists_heatmap` and `fig_public_hidden` in the same folder |

## Record of the experiment

### Speed check and selection block (11–12 November 2026)

All six servers ran the set-up check, the speed check, the smoke test and the selection block at repository commit `7657ca96`, with g++ 11.4.0 and the two slots `0,1,2,3` and `4,5,6,7`. The six servers built identical binaries for all 40 solvers.

Speed check, mean of three repetitions per slot, in seconds for the same fixed work:

| Server | One slot busy | Both slots busy | Difference |
|---|---|---|---|
| PARTINA | 29.83 | 30.96 | +3.8% |
| DASTILA | 29.42 | 29.59 | +0.6% |
| DIRISTA | 29.57 | 30.01 | +1.5% |
| MANDETA | 29.42 | 29.75 | +1.1% |
| LYDRA | 29.46 | 30.02 | +1.9% |
| MIRGETA | 29.47 | 29.68 | +0.7% |

Selection block: 200 runs per server, 1,200 in total, started between 17:57 and 20:18 on 11 November and finished between 10:19 and 12:41 on 12 November. No run exceeded the time limit and none was killed. No run had more solver tasks than the main thread and 4 workers.

- **Feasibility.** 1,193 of the 1,200 runs are feasible. The 7 infeasible runs are specialists on an instance that is not their focus instance: `i05-v05` on i16, i20 and i28; `i21-v06` on i20 and i28; `i02-v07` and `i25-v07` on i28.
- **Selection.** Every specialist is feasible on its focus instance and every generalist on all 30 public instances. All 40 last commits are the final solvers; no version was passed over.
- **Disturbed runs.** Three runs, all on LYDRA, had more than 48 seconds of CPU time taken by other processes on their cores: `g08-v08` on i26 (76.2 s), `i23-v05` on i06 (53.1 s) and `i21-v06` on i29 (49.4 s). All three were feasible. On the other five servers the highest value was 40.1 s.

### Main block and merge (12–26 November 2026)

The main block started on the six servers between 18:17 and 18:28 on 12 November 2026 and its last run ended on 25 November. Disturbed runs were redone on 26 November. The merge check (`harness/merge_main.py`, `results/main/check.md`) found no problem.

- **Runs.** 24,000 of 24,000, each instance on its assigned server only, with g++ 11.4.0 and identical binaries on all six servers. No run exceeded the time limit and none was killed; the wall time was 581.0 to 597.8 seconds.
- **Feasibility.** 23,918 runs are feasible. The 82 infeasible runs come from 11 specialists and fall on four instances: i28 (43), i20 (26), i16 (10) and m16 (3). No generalist run is infeasible.
- **Disturbed runs.** 26 runs in total (3 in the selection block, 23 in the main block) had more than 48 seconds of CPU time taken by other processes on their cores. They are kept in `results/main/<SERVER>/disturbed/` and were run again; no run in the final table is disturbed.
- **Threads.** 23,391 runs peaked at 5 solver tasks (the main thread and 4 workers), 600 at 4 and 9 at 6. The 9 are runs of `i11-v09`, `i19-v10` and `i30-v08`, the solvers that stop their four threads and start four new ones several times in a run. The likely cause is that the old threads had not yet disappeared from the count when the new ones started; this was not examined further.

The analysis (`harness/analyze_main.py`) was committed before the merge (commit `cdbc425d`). Its output is in `results/main/summary/`.

### Deviations

| Date | What | Reason |
|---|---|---|
| 12 November 2026 | The servers' results reach the laptop through git (each server commits and pushes `results/main/<SERVER>/`), not as packed files | Simpler to operate by hand; the content is the same |
| 12 November 2026 | The selection list was written from records in which LYDRA's three disturbed runs had not yet been redone. They were redone on LYDRA on 12 November between 17:44 and 18:04 (`harness/run_main.sh select --redo-disturbed`), before `main` started there; all three reruns are feasible, so the selection is unchanged. The selection check is repeated on the final records | Only one of the three (`g08-v08` on i26) enters the selection rule, and it was feasible in both runs |
| 12 and 26 November 2026 | The review of the 40 final solvers for embedded solutions or instance-specific data was not done before `main`. It was done on 26 November 2026, after the runs, and by Claude Code (Claude Fable 5.2) at the experimenter's request instead of by a person. All 40 solvers pass | The review needs no runs and a solver that fails it is excluded afterwards; the automatic check flagged nothing that looks like embedded data |
| 26 November 2026 | The check of a random 20% of the codings of the 30 specialists by a person (Q1) is not made. The codings stand as made by Claude Code. Their only check is the repetition of five of the 30 codings | Decision of the experimenter. The paper states that the codings were made by a language model and not checked by a person, and lists this as a limitation |
| 26 November 2026 | Added for a figure, after the results were known: the mean gap of each of the five finalists to the best known score on the hidden instances, from their published runs, by the definition used for the solvers (`harness/plot_main.py`, `results/main/summary/finalists_hidden_gap.csv`). It is descriptive; no test uses it. The means are 2.1% (SDU), 3.3% (V777V), 5.6% (UGent), 7.6% (Ortec) and 21.5% (Twente). Single instances weigh heavily in them: the largest gap of Twente on one instance is 298% | The planned comparison with the finalists is by competition rank; the gap puts them on the axis used for the 40 solvers |
| 26 November 2026 | Added to the paper, after the results were known: one sentence in Section 5.5 that sets the competition ranks of the generalists (8.80 to 12.40) next to the mean rank that the organisers report for their own later method ranked with the five finalists on the hidden instances (21.6, against 24.3 for the winner; Zanazzo et al., SSRN 5376065, Table 4). No run and no test; the two rankings are separate pools and the machines differ, and the paper says so | An open decision of the paper outline, taken by the experimenter; a published result, used as published |
| 27 November 2026 | Added for Section 5.2 of the paper, after the results were known: a direct file comparison of the first committed version of each generalist with `solvers/i22.cpp` (identical in g01, g03, g04, g07, g08 and g09; changed in g02, g05, g06 and g10). It is descriptive and uses no run | The ten codings name i22 as the base of every generalist; the file comparison checks this without the language model |
| 27 November 2026 | Added for Section 5.4 of the paper, after the results were known: the number of lines of each final generalist against its mean rank among the 40 solvers. The four generalists with the best mean ranks on both sets (g10, g05, g01, g08) have the four longest sources (786 to 914 lines), the four with the weakest (g02, g06, g07, g04) the four shortest (626 to 702 lines); Spearman correlation between lines and mean rank −0.84 on the public and −0.88 on the hidden instances; commits coded `speed`: 3 to 7 in the best four, 0 to 2 in the other six. Descriptive, without a test | Seen when the codings of the generalists were read; all ten generalists start from the same specialist, so the length is a rough measure of what a session added. Ten solvers, not planned: reported with these limits |
| 27 November 2026 | RQ1 of the paper is extended: it also asks how the agent's method relates to the methods of the competition entries and of the published work on the problem. Answered in Section 5.2 by a comparison of method families as their authors describe them; no code is compared and no run is used | Asked for in the authors' review of the Introduction. Kept inside RQ1 and not made a separate question, because the sandbox ruled out the MILP solvers of most strong entries and only method families are compared |
| 28 November 2026 | The repository was tidied for publication, by decision of the authors. Removed, and kept in the git history up to commit `f35f6bef9`: the runs on the earlier server (`results/e3/`, `results/e4/`, `results/summary/`, `results/final_on_focus/`; 54,168 files), the note on new best solutions sent to the organisers in October 2026 (`results/note/` and its scripts), the unused script for running another team's solver (`harness/calibrate.sh` and its two settings), and the sessions that read the literature for the earlier plan (`analysis/lpaper/`, `analysis/lsynth/`, their prompts and merged tables). Scripts that only served these parts were removed, and the remaining scripts no longer refer to them. The README became a short entry page; its earlier text is `STUDY.md`, unchanged except for the list of files. `CLAUDE.md` and `PAPER_STRUCTURE.md` are no longer tracked | None of the removed material is a result of the paper. After the change, the merge of the annotations, the analysis and the figures were run again and give the same output |
| 28 November 2026 | The disguise probe a30, started at 05:54:36, was cut off by a shutdown of the laptop at 06:04, about ten minutes after its start. It had made one commit (06:01:29, "SA solver v1"). The partial record is kept in `probes/_aborted/disguise-a30-20261128-0554/` with a `NOTE.txt` and is not one of the ten sessions. a30 is to be run again with the same command | An interrupted session, not a result. The other nine disguise sessions and the five recall sessions ended normally |
| 28 November 2026 | The rule "no new development sessions" (10 November 2026) is lifted by the authors for two probes only: a recall test and specialist sessions on the problem in disguise (section "Probes" above). New files: `harness/make_disguise.py`, `harness/run_probe.sh`, `harness/probe_recall_init.sh`, `harness/probe_report.py`, `prompts/disguise_prompt.md`, `prompts/disguise_description.tex`, `prompts/recall_prompt.md`, `workspace_disguised/`; new settings `PROBE_SECONDS`, `PROBE_BUDGET_USD`, `RECALL_SECONDS`, `RECALL_BUDGET_USD` in `config/versions.txt`. No existing setting was changed | To narrow down why the agent chose simulated annealing. The probe sessions produce no solver of the study and no evaluation run |
| 28 November 2026 | Added for Section 5.2 of the paper, after the results were known: a search of the readable text of the 40 development session logs for the names of other methods and for references to published work (`harness/check_log_mentions.py`, output `results/analysis/log_mentions.txt`). Simulated annealing is named in 39 logs and local search in 4; no log names tabu search, a genetic or evolutionary method, metaheuristics, MILP or integer programming, constraint programming, branch and bound or a solver product, and none refers to a published method or paper. Two specialist logs (i02, i18) say that the agent does not know the best published score of its instance. Descriptive | Asked for by the authors: the paper offers the model's prior knowledge as a plausible explanation of the choice of simulated annealing, and states what the logs show about it. The encrypted reasoning of the model is not part of the search |
| 27 November 2026 | Added for Section 3.3 of the paper, after the results were known: a comparison of the score table that the generalist sessions received (`general_reference/scores.csv`, earlier server) with the same 9,000 combinations in the main experiment (`harness/compare_score_table.py`, output `results/main/summary/score_table_comparison.txt`). The 30 solver sources are identical. Spearman correlation of the specialists' order 0.993; the median cost of a specialist on an instance is higher in the main experiment by a median of 0.36% (higher in 87.5% of 893 pairs, within 1% in 89.0%); infeasible runs 70 in the table and 79 in the main experiment. Descriptive, without a test | Asked for by the authors on reading Section 3.3: the paper says the table is separate from the evaluation runs, and the reader should know how far the two agree. This is the one use of numbers from the earlier server, and it concerns only the score table |
| 11 November 2026 | The servers are not identical in software: PARTINA runs Ubuntu 22.04.2 and the others 22.04.5; LYDRA runs kernel 6.8.0-106 and the others 6.8.0-138 | Found at set-up; the compiler, the binaries and the measured speed agree (table above) |

## Changes from the plan of 8 November 2026

- One experiment (every solver on every instance) replaces the chain E3, E4, E5, F, in which each step chose what the next one ran.
- Six 8-core servers replace the one 32-core server, and all runs are redone on them.
- All 40 solvers run on the hidden instances, not only the generalists and one specialist.
- The control sessions (C), the recall questions (R), the code similarity (Sim), the literature comparison (L), the version runs (E3) and the small and long-horizon instances (OOD) are dropped.
- The codings of the generalists (AG) are an open decision.
- New: the instance-to-server assignment, the speed check, the measurement of other load on a run's cores and the rule for disturbed runs.
