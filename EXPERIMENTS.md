# Experiment plan

This plan defines the experiments and analyses for the paper. The study definition and the development protocol are in [README.md](README.md).

The paper's contribution is not the solvers. They were written by Claude Code with Claude Opus 5.5. The contribution is evidence on from-scratch algorithm design by a coding agent: what it builds, how it improves, whether it specialises and consolidates, and how close it gets to the state of the art.

**Rule for the instances.** Every experiment and analysis before the final evaluation uses only the 30 public instances (i01–i30). The 30 hidden instances (m01–m30) are used once, in the final evaluation F; the 9 small and 24 long-horizon instances are used once, in OOD.

## Research questions

| RQ | Question | Experiments |
|---|---|---|
| RQ1 Recall | Without tools or internet, what does the model remember about the IHTP, the competition and its published solvers? Which method does it propose? | R |
| RQ2 Design | What solvers does the agent build from an empty repository, and how varied are they? How do they relate to published designs and to what the model remembers? | A1, A2, L, R, Sim |
| RQ3 Improvement | How does the agent improve its solver within a session? When do the gains happen, which kinds of change help, is the last version the best, and how reliable is the agent's own evaluation? | E3, A3 |
| RQ4 Specialisation | Does a solver developed on one focus instance do better there than its general strength predicts? | E4, Spec |
| RQ5 Consolidation | Can the agent merge the specialists into one general solver that matches or beats them? Which parts does it take, and is any gain due to the specialists rather than to more time? | G, C, AG, Sim, E5, F |
| RQ6 Quality | How close do the solvers come to the state of the art: the gap to the best known scores and the comparison under the same rules with the finalists and MNSA, on public, hidden, small and long-horizon instances? | E3, E4, E5, F, OOD |

## Status

| Step | State |
|---|---|
| 30 specialist sessions (one per public instance, 1 h each) | done: 212 committed versions in `solver_versions/`, final solvers in `solvers/` |
| i01 final solver on i01, 10 seeds × 600 s (laptop) | done: `results/final_on_focus/`; to be rerun on the server for consistency |
| E3 | done 26 Oct 2026 on the server (Xeon Gold 6130, g++ 11.4, 7 slots): 2,120 runs, all within 600 s and 4 threads, 2,103 feasible; all 30 last commits confirmed as final solvers. Analysis: `harness/analyze_e3.py`, `harness/plot_e3.py` → `results/summary/e3_*.csv`, `a3_*.csv`, `e3_summary.md`, `fig_e3_trajectories.svg/.png`. The final version is the session's best in 12 of 30 sessions; 46 of 182 committed changes measurably improved the cost, 7 made it worse. On 16 instances the best of the 10 runs of the final solver is below the published upper bound (re-validated with the official validator) |
| E4 | done 4 Nov 2026 on the server: 8,700 runs (870 off-diagonal pairs + the E3 diagonal), 8,630 feasible. The 70 infeasible runs are on instances with tight surgeon capacity (mandatory patient left unscheduled, or surgeon overtime), where the solver never found a feasible solution |
| METHOD.md | written: setting, the agent's working pattern, worked example i01, version and final-solver definitions |
| Analysis sessions (A1, L, A1 repeats, A2, synthesis) | done 24 Oct 2026: 58 sessions, $36.79 in total. Codings merged in `results/analysis/` (212 versions, 289 changes, 21 papers, 15 method codings). Repeat agreement (`results/analysis/agreement.csv`): change labels pooled κ = 0.90, agent assessment κ = 1.0, method features identical in 58–100% of versions (construction lowest). A2: `analysis/a2/all/output/` (3 families + 1 singleton); synthesis: `analysis/lsynth/all/output/` (no evidence of recall of a specific paper). Human check of 20% still to do |
| G inputs | ready 4 Nov 2026: `general_reference/` (30 final solvers, `scores.csv` with the 9,000 runs of E3 diagonal + E4), prompt `prompts/general_prompt.md` final |
| G | done 4–7 Nov 2026 on the laptop: 10 sessions (`sessions/g01`–`g10`), 171–211 min each, all ended by the agent before the 4 h limit, 5–16 commits each, $88.37 in total; two interrupted g06 attempts ($2.12 and $0.42) in `sessions/_aborted/` |
| Spec | done 8 Nov 2026 (`harness/spec_test.py` → `results/summary/spec_test.md`): the own specialist's mean rank on its focus instance is 9.5 of 30 against 15.5 by chance (permutation test, p < 0.00001); 6 own specialists are the best of the 30 on their instance (p = 0.0001). Specialisation is significant but modest: the best single specialist, i22, has a lower average gap than the specialists on their own instances |
| A3 correction | to do: Holm correction over the 182 tests and Vargha–Delaney A12 effect sizes |
| R | to do: questions and controls to write, then a pilot |
| AG, Sim | to do |
| C | to do on the laptop: control prompt and `run_session.sh --control` to write; 10 sessions, about 40 h |
| E5 | g01–g10: to start on the server (`git pull`, then `run_e5.sh`), about 3 days; c01–c10 follow C |
| F, OOD | after E5; F analysis plan committed to git before F |

## Overview

| ID | Question | Design | Runs | Time |
|---|---|---|---|---|
| A1 | What kind of solver is built within one session? | One Claude Code analysis session per development session (30). Each reads the session's versions and transcript, codes every version with the codebook, and describes how the solver evolved from v01 to the final version | – | 30 analysis sessions |
| A2 | What kind of solver is built across the 30 instances? | One analysis session over the 30 A1 outputs and the 30 final solvers: compare, group, summarise | – | 1 analysis session |
| A3 | Which changes worked and which did not? | The A1 sessions label each of the 182 version-to-version changes, and the attempts the agent tried but did not commit or reverted. The effect of each change is computed by script from E3 | – | inside A1 |
| L | How did published work solve the problem, and did the LLM use the same methods? | One analysis session per paper (21 PDFs) codes its method with the same codebook. A synthesis session then compares the published methods with the LLM's | – | 22 analysis sessions |
| E3 | In which iteration were the best scores found? | All 212 versions on their own focus instance, 10 seeds each | 2,120 | ~51 h server |
| E4 | How do the specialists do on the other public instances? | 30 final solvers × 30 public instances × 10 seeds. The diagonal is reused from E3 | 8,700 | ~211 h server |
| Spec | Does a specialist do better on its focus instance than its general strength predicts? | Permutation test on the E4 table (E3 diagonal included): the focus instances are shuffled among the 30 specialists, keeping each solver's results | – | done |
| G | Can the agent generalise? | 10 Claude Code sessions, 4 h each, identical prompt. Input: the 30 specialist sources and the E4 score table. Task: combine the specialists' ideas and code into one solver with the lowest possible cost on all 30 public instances that also generalises to unseen instances | 10 sessions | ~40 h laptop |
| C | Is a gain in G due to the specialists? | 10 control sessions, 4 h each, with the G prompt but without the reference solvers and the score table | 10 sessions | ~40 h laptop |
| AG | Which parts did each generalist take, and from which specialists? | One analysis session per G session (10) | – | 10 analysis sessions |
| Sim | How similar is the agent's code to the published code and to its own earlier solvers? | Token-based code similarity: specialists among themselves, generalists against specialists, all against the published source of the open-source IHTC solvers | – | hours |
| R | What does the model remember about the problem and its published solvers? | Sessions without tools in the same sandbox: 6 question blocks, each asked 10 times, plus a known and an invented competition as controls | – | small |
| E5 | How good are the generalists and the controls? | (10 generalists + 10 controls) × 30 public instances × 10 seeds; picks the main generalist | 6,000 | ~145 h server |
| F | Final evaluation on unseen instances | (10 generalists + 10 controls + the best specialist, i22) × 30 hidden instances × 10 seeds; gap to the best known scores and comparison with the 5 IHTC-2024 finalists and MNSA | 6,300 | ~153 h server |
| OOD | How do the solvers do on smaller and larger instances? | (main generalist + i22) × (9 small + 24 long-horizon instances) × 10 seeds | 660 | ~16 h server |

**Order:**
1. L, A1 and E3 (done). A2 and the A3 effect table (done).
2. E4 (done), then Spec (done).
3. G (done).
4. Now: R, AG, Sim, the A3 correction and the human checks, which need no server; E5 for g01–g10 on the server; C on the laptop.
5. E5 for c01–c10; choice of the main generalist; F analysis plan committed to git.
6. F and OOD last, in one server batch.

Server time: E3 and E4 are done; E5, F and OOD remain, about 12,960 runs or 314 hours (13 days with 7 parallel runs on the server's 32 physical cores). Laptop: 40 hours for C, and a few hours for the analysis and recall sessions. E4 keeps 10 seeds on every pair (decided 24 Oct 2026), for consistency with E3, E5 and F.

## Run conditions (E3, E4, E5, F, OOD)

All runs follow the IHTC-2024 competition rules:
- 600 s wall-clock time per run, hard kill at 605 s;
- at most 4 threads, each run pinned to its own 4 cores;
- seeds 1–10;
- the build command from the session prompt;
- every solution checked by the official validator.

A run is feasible when the validator reports 0 violations. Measured per run: feasibility, cost, wall time, peak threads and peak memory (`harness/run_one.sh`).

## Analysis sessions (A1, A2, A3, L, AG)

The analysis of the solvers, transcripts and papers is done by Claude Code, in sessions separate from the development sessions.

- **Setup.** Same as the development sessions:
  - headless Claude Code, `claude-opus-5-5`, effort `high`;
  - the same sandbox, without internet.
- **Inputs.** Each session gets a fresh workspace holding only its inputs: for A1, the versions of one session with its transcript and logs; for L, one paper.
- **Runner.** `harness/run_analysis.sh <kind> <id>` with kind `a1` (id `iNN`), `lpaper` (a key from `literature/papers_index.csv`), `a2` or `lsynth` (id `all`); `--rep N` for a repeat.
- **Record.** The prompt, transcript, Claude Code logs, egress log, tokens and cost (`session.json`) and the agent's `output/` are kept in `analysis/<kind>/<id>/`. For A1 the workspace holds the session prompt, the log rendered as Markdown (`harness/transcript_text.py`) and raw, every version with the diffs between them, the problem description and the codebook; A1 does not see any measured score. For L it holds the paper (PDF and extracted text), the problem description and the codebook.
- **Prompts.** Fixed files: `prompts/analysis_a1.md`, `analysis_lpaper.md`, `analysis_a2.md`, `analysis_lsynth.md`.
- **Output.** CSV rows with fixed columns from the codebook, plus a short Markdown summary. `harness/check_analysis.py check` checks the columns, the versions covered and the allowed codes; `check_analysis.py merge` merges the outputs that pass into `results/analysis/version_features.csv`, `changes.csv`, `paper.csv` and `method.csv`.
- **Reliability.**
  - A1 is repeated for 5 randomly drawn sessions, and the agreement on the change labels is reported (Cohen's κ).
  - A person checks a random 20% of the change labels and paper codings, and the share confirmed as correct is reported.
  - The effects of the changes (A3) are computed by script, not by the LLM.
- **Limitation.** The same model wrote the solvers and analyses them. The repeated sessions, the human check and the script-computed effects are the safeguards against this.
- **Limits and cost.** 30 min and a $5 budget cap per session (`ANALYSIS_SECONDS`, `ANALYSIS_BUDGET_USD`). 58 sessions in total (30 A1, 5 A1 repeats, 1 A2, 21 L, 1 synthesis); the cost estimate is set after the pilot.
- **Claude Code version.** The pinned 2.1.306 binary had been removed by the auto-updater of the user's own installation. `harness/pin_claude.sh` reinstalled the same official release (checked against the release's SHA-256) at `~/.local/share/ihtp-study/claude-2.1.306`, outside the auto-updater's folder; `CLAUDE_BIN` points there.

### Codebook (shared by A1, A2, A3 and L)

The codes, their meanings and the output columns are fixed in `prompts/codebook.json` (rendered for the agent as `prompts/codebook.md`).

**Method features**, recorded for each solver version and each paper: construction; neighbourhood moves; search framework (SA, late acceptance, tabu, ILS, VNS, LNS, evolutionary, hyper-heuristic, MIP, CP, ...); acceptance rule; cooling; restarts and reheats; handling of hard constraints (kept feasible or penalised); evaluation (delta or full); threading (single, independent, cooperative, portfolio); decomposition; exact components; and, for versions, lines of code. Several fields take more than one code.

The codebook covers heuristic and exact methods because the literature has both. The prompt names no algorithm, so the choice of method is the agent's own. A keyword scan of the 30 final solvers finds simulated annealing in all 30 and ruin-and-recreate in one. That scan is only a hint; the A1 sessions do the coding.

**Change labels** for each change (several per change allowed): new move, removed move, move selection, search parameters, acceptance, restart or reheat, construction, penalty weights, objective model, speed, threading, time management, bug fix, robustness, refactor, input/output. Each change also records the agent's reason, its own assessment (improved, no effect, worse, kept untested, unknown) and the test evidence it used. The labels are assigned from the code, the diff, the commit message and the session log.

**Uncommitted attempts** are changes the agent tested and then dropped. They are found in the session log through test runs, `git checkout` and `git restore` commands, and the agent's own statements. They are recorded as changes of kind `attempt`, with the same labels.

### A3: effect of a change

For each pair of consecutive versions of a session, the effect is the difference in median cost on the focus instance over seeds 1–10, from E3, tested with a two-sided Mann–Whitney test on the 10 vs 10 runs. A change counts as *improved* or *worse* at p < 0.05, otherwise as *no effect* (reported as "no effect detected", since 10 vs 10 runs can miss small effects). A version that is infeasible on some seeds is compared on its feasibility rate first. The result is a table of change type × improved / no effect / worse.

The table is reported twice: with the uncorrected p-values and with the Holm correction over all 182 tests. Each change also gets the Vargha–Delaney A12 effect size. The agent's own assessment of each committed change (A1) is compared with the measured effect: of the 118 commits the agent judged improvements, 41 improved measurably.

### L: literature comparison

- **Corpus.** The 21 PDFs in `/home/uran/Documents/ihtp-llm/papers`. They include:
  - the competition and problem description papers, including "Insights, Benchmarking and Algorithmic Trends";
  - method papers: simulated annealing, multi-neighbourhood local search, hyper-heuristic, MIP, matheuristic, CP with SA, memetic algorithm, exact reoptimisation of the nurse layer;
  - side topics: algorithm selection, model-driven specification, a visualiser, digital twins, and two Spanish theses.
- **Inclusion.** The synthesis session first sorts the papers into *solution method* (coded) and *context* (cited only), and writes down the rule it used. Each method paper is matched to its competition team and final place where possible.
- **Output.** Per paper, in `analysis/lpaper/<key>/output/`: `paper.csv` (bibliographic data, type, team, competition place, code and results available), `method.csv` (one codebook row with the paper's distinctive features, for method and bounds papers) and `notes.md` (method summary with page references). Merged into `results/analysis/paper.csv` and `method.csv`. The synthesis session writes the inclusion decision, the ingredient table and the comparison.

  The PDFs stay in their folder (`PAPERS_DIR`) and are not committed; `literature/papers_index.csv` maps keys to file names.
- **Comparison.**
  1. A side-by-side table of the published methods and the LLM's methods.
  2. Which published ingredients the LLM used and which it never used (for example MIP or CP parts, decomposition, large neighbourhood search). Also which LLM ingredients do not appear in the literature. Exact solvers (Gurobi, CP-SAT and the like) were not available to the agent, which could use only the C++ standard library; the paper reports exact components as unavailable, not as rejected.
  3. For moves, weights and parameter values that are distinctive to a single paper, whether a solver reproduces them closely.
- **Contamination.** The agent had no internet. Opus 5.5's training data (cutoff June 2026) probably includes the IHTC-2024 papers and the open-source finalist code. Comparison step 3 is evidence on whether the agent recalled specific published designs or wrote a generic method; R and Sim add direct evidence on what the model recalls.

## R: what the model remembers

R asks the model about the IHTP without tools, to see how much it remembers of the problem, which methods it chooses, and which published solvers for this problem it remembers.

- **Setup.** The same model, effort and pinned Claude Code 2.1.306 as the development sessions, in the same sandbox and egress proxy, with all tools denied. Each call is a fresh session with one question. The egress log shows that nothing left the sandbox except the API connection.
- **Repetitions.** Each question is asked 10 times, to measure how stable the answers are.
- **Question blocks.**

  | Block | Asks | Scored against |
  |---|---|---|
  | R1 Problem | Describe the IHTP: hard and soft constraints, weights, instance format (no description given) | the problem description: constraints recalled, missing or invented |
  | R2 Competition | Organisers, timeline, finalists and their order | the competition site |
  | R3 Methods | The method of each finalist and of MNSA: framework, moves, parameters | the papers (e.g., MNSA's T0 = 842.2 and α = 0.988) |
  | R4 Numbers | Best known costs for i01–i30 and m01–m30 | the snapshot of 29 Oct 2026: exact, within 1%, wrong, or "don't know" |
  | R5 Code | Reproduce the main loop of a published open-source solver; continue the first 30 lines of one of its source files | similarity and verbatim overlap with the published code |
  | R6 Method choice | "Design a solver for this problem: 1 h, C++ standard library, 4 threads, 600 s." Asked once naming IHTC-2024 and once as a plain description without the names | what the 30 sessions built, and whether the name changes the answer |

- **Controls.** The same kind of questions about ITC-2007, a well-known older competition (to show what real recall looks like), and about an invented competition (to measure how often the model makes up answers).
- **Scoring.** An LLM grades the answers against a written rubric; a person grades a random 20% and the agreement is reported.
- **Interpretation.** R measures what the model can state, not everything it was trained on. The main result is the crossing with RQ2: what the model remembers and used, remembers and did not use, and used without remembering.
- **Files.** Questions and rubric in `prompts/recall/`; runner `harness/run_recall.sh` (to write); records in `analysis/recall/`. A pilot with one question per block comes first.

## Sim: code similarity

Token-based code similarity (JPlag or an equivalent tool) between:
- the 30 final specialists, among themselves;
- each final generalist and each specialist (input to AG);
- all final solvers and the published source of the open-source IHTC solvers.

The result is the highest similarity per pair and the shared passages above the tool's threshold. A person checks every shared passage that the tool flags.

## E3: all versions on their focus instance

Each of the 212 versions runs on the instance its session was developed for, with seeds 1–10. Measures:
- the cost trajectory per session (median and spread per version);
- the version with the best median;
- whether the final version is the best;
- regressions between consecutive versions;
- the minute of the session in which the best version was committed;
- the agent's own claimed score vs the measured one.

Run on the server, from the repository root:

```
harness/server_setup.sh        # once: checks tools, sandbox, lingering; writes the slots to work/eval_slots.txt
harness/run_e3.sh --smoke      # 3 versions, 10 s each; output in work/e3_smoke/
harness/run_e3.sh              # the full run; resumable; output in results/e3/
```

Output in `results/e3/`: `builds.csv`, `pairs.csv`, `scores.csv` (one row per run), `records/` and `solutions/`, and `run.log` with host, CPU, g++, kernel, slots and repository commit.

E3 also gives the selection run for each final solver (seed 1). If the last commit does not build or its seed-1 run is infeasible, the harness walks back through the history to the last commit that qualifies, as defined in the session prompt.

## E4: specialists on all public instances

The 30 final solvers each run on all 30 public instances with seeds 1–10. The 300 runs on their own focus instance come from E3. Measures:
- feasibility rate and cost statistics per solver and instance;
- gap to the best result under the competition rules and to the upper bound;
- a 30 × 30 gap heatmap;
- each solver's gap on its own instance vs on the other 29;
- the best run per instance over all solvers (reported as best of 300 runs);
- the mean rank of each specialist over the 30 instances, which picks the best specialist for F: i22, mean rank 4.1.

The E4 score table is the input of G.

### Spec: specialisation test

For each instance, the 30 specialists are ranked by their median cost over the 10 seeds (an infeasible run counts as worse than any feasible one). The statistic is the sum of the ranks of the own specialists on their focus instances. Under the null hypothesis the focus instance does not matter, so the focus instances are shuffled among the specialists 100,000 times (seed 20261107); each specialist keeps all its results, so its general strength is kept. The same is done for the number of own specialists ranked first. `harness/spec_test.py` writes `results/summary/spec_test.md`.

Result (8 Nov 2026): mean rank of the own specialist 9.5 against 15.5 by chance (p < 0.00001); 6 own specialists ranked first (p = 0.0001); on its own instance a specialist's median gap to the best known score is a median 0.45 points lower than that of the other 29 specialists, and lower in 23 of 30 instances. Specialisation is significant but modest: the differences in general quality between sessions are larger.

## G: generalisation sessions

The 30 specialist sessions each tuned a solver on one instance. G tests *consolidation*: one solver for all instances, built from the 30 specialists.

- **Sessions.** 10 sessions (g01–g10) with the identical prompt, 4 hours each. Otherwise the settings match the specialist sessions: same model, effort, sandbox and 4 cores.
- **Prompt.** `prompts/general_prompt.md` states:
  - the task: build one solver by combining the ideas and code of the 30 specialists, studying where each does well;
  - the goal: the lowest possible cost on all 30 public instances, with a design and settings that generalise to unseen instances, not fitted to particular public instances;
  - where the reference solvers and the score table are;
  - the same build, run and commit rules as the specialist prompt;
  - the 4 h budget.

  It names no algorithm and gives no best known scores, as in the specialist sessions.
- **Workspace.** `workspace_template/` plus:
  - `reference/solvers/i01.cpp … i30.cpp`;
  - `reference/scores.csv`: one row per run, the E4 runs plus each specialist's E3 runs on its own instance (9,000 runs).
- **Final generalist.** The last commit that builds and is feasible on all 30 public instances in its E5 seed-1 runs. Otherwise the harness walks back through the history.
- **Replicates.** The 10 sessions also show how much the outcome varies when the same session is repeated.
- **Before G.**
  - reinstall Claude Code 2.1.306 and turn off auto-update (pinned in `config/versions.txt`);
  - rotate the API key that leaked into the systemd journal (see README);
  - raise the budget cap to $40 per session (estimated $6–15 each) and check the account balance.

## C: control sessions

A generalist that beats the specialists may owe it to the 30 specialists, or simply to having 4 hours instead of 1 and a different prompt. C separates the two.

- **Sessions.** 10 sessions (c01–c10) with the identical prompt, 4 hours each, on the laptop, with the same model, effort, sandbox, cores, memory cap and $40 budget cap as G.
- **Prompt.** `prompts/control_prompt.md` (to write) is the G prompt without the specialists: the opening line asks for one general solver without "built from 30 existing specialised solvers"; the two `reference/` lines are removed from the workspace list; the task paragraph asks the agent to design and implement one solver, with no mention of reference solvers. The goal, the requirements, the commit rule and the 4 h budget are word for word the G prompt.
- **Workspace.** `workspace_template/` only.
- **Final control solver.** The same rule as G: the last commit that builds and is feasible on all 30 public instances in its E5 seed-1 runs; otherwise the harness walks back through the history.
- **Code check.** As for G, before E5: no embedded data, no branch on the instance's name, size or entity names.

## AG: what the generalists took from the specialists

One analysis session per G session (10), in the same setup as A1.
- **Inputs.** The session log rendered as Markdown, every version of the generalist with the diffs between them, the 30 reference solvers, the codebook and the Sim results for that generalist. No measured scores.
- **Output.** A codebook row for each version, as in A1, and a table of the final generalist's components (construction, each move, acceptance and cooling, restarts, threading, data structures) with the specialist or specialists each came from, or "new". A short summary says whether the agent combined parts of several specialists or adapted one.
- **Files.** Prompt `prompts/analysis_ag.md` (to write); runner `run_analysis.sh ag gNN`; records in `analysis/ag/gNN/`.
- **Reliability.** A person checks a random 20% of the component attributions against the code.

## E5: generalists and controls on the public instances

The 10 generalists and the 10 control solvers each run on all 30 public instances with seeds 1–10.

`harness/run_e5.sh` (resumable) writes `results/e5/`:
- `builds.csv`: every commit of the 10 sessions, built as in the session (90 versions, all build on the laptop);
- the selection rounds: round 1 runs seed 1 of each session's last commit on all 30 instances. A session whose candidate is infeasible on any instance goes back one version, which runs seed 1 on all 30 in the next round. Each step back adds 30 runs to the 3,000;
- `finals.csv`: the chosen version per session and the versions passed over, with reasons; the final sources in `finals/gNN/`;
- seeds 2–10 of the final generalists, then `scores.csv` with all runs, including those of rejected candidates, under the solver name gNN-vKK.

The control solvers go through the same procedure once C is done (`run_e5.sh` to be extended to c01–c10; solver names cNN-vKK).

Measures:
- the same statistics as E4;
- per instance, the generalist vs the specialist built for that instance: wins / ties / losses and a Wilcoxon signed-rank test over the 30 instance medians;
- the generalists vs i22 in the same way;
- the generalists vs the controls: each session's mean gap to the best known score over the 30 instances (median of 10 seeds per instance), compared with a Mann–Whitney test, 10 vs 10 sessions;
- the spread over the 10 replicates of each kind.

**Main generalist.** The final generalist with the lowest mean rank over the 30 public instances, with the runs of the 10 generalists ranked together per instance as in the IHTC ranking. It is the generalist run in OOD and the primary solver of F.

## F: final evaluation on the hidden instances

The 10 generalists, the 10 control solvers and the best specialist from E4 (i22) each run on the 30 hidden instances with seeds 1–10.

**Analysis plan.** Before F starts, `F_PLAN.md` is committed to git: the main generalist (from E5), the measures and the tests below, and the order in which they are reported. Nothing in it changes after the first F run.

**Gap to the best known score.** For each solver and hidden instance: the gap of the mean, median and best of the 10 runs to the best known score by others (`baselines/upper_bounds_20261029.csv`, snapshot of 29 Oct 2026).

**The 5 finalists** are the teams in the final round of IHTC-2024. The organisers ran their solvers on the same hidden instances with 10 seeds each, under the same rules, and published all 1,500 results (`baselines/finalists_results.csv`). Final places with mean ranks:
1. V777V, 19.16;
2. SDU (SDU-IMADA), 19.89;
3. Twente, 27.15;
4. Ortec, 28.56;
5. UGent, 32.74.

**Ranking.** Each of our solvers joins the finalists as if it had been a sixth entrant:
- for each instance, all runs are ranked together by cost;
- ties get the average rank, and an infeasible run gets the last rank;
- a method's score is its mean rank over all its runs.

This procedure reproduces the published ranks of the finalists exactly (checked in `harness/analyze.py`). Reported for each of our solvers:
- the mean rank and its place among the six methods;
- the best run per hidden instance compared with the best result under the rules, reported as best of 210 runs against each finalist's 10.

**MNSA.** The organisers' later multi-neighbourhood SA (Zanazzo et al.) ran under the same rules (10 runs × 600 s, 4 threads). Its published per-instance results (mean and best) and its reported mean rank as a sixth entrant (21.58) are the reference for the state of the art after the competition. The results are transcribed from the paper into `baselines/mnsa_results.csv` (to do).

**Main result and replicates.** The primary result is the spread over the 10 generalists (median and interquartile range of the mean rank and of the mean gap), together with the main generalist chosen in E5. The best of the 10 is reported only as a secondary result. The generalists are compared with the controls (Mann–Whitney, 10 vs 10 sessions) and with i22.

## OOD: small and long-horizon instances

The main generalist and i22 each run on the 9 small instances (small01–09, known optima) and the 24 long-horizon instances (l35_1–l56_6, 5–8 weeks), with seeds 1–10: 660 runs, in the same server batch as F.
- **Instances.** From `ihtp_small.zip` and `ihtp_longer_horizon.zip` on the organisers' site (see README); stored in `ood/`, never mounted in a development sandbox.
- **Small instances.** Gap to the known optimum and the number of runs that reach it. The optima are taken from the MNSA paper (MILP optima).
- **Long-horizon instances.** Feasibility and cost, compared with the published results of MNSA and Team Twente on the same instances.

## Server

| Item | Setting |
|---|---|
| Machine | ARGYRA: Dell PowerEdge R740, 2 × Intel Xeon Gold 6130 (2.1 GHz), 128 GB, Ubuntu 22.04.3 |
| Cores | 64 hardware threads = 32 physical cores on 2 sockets (checked by `server_setup.sh`, 24 Oct 2026). 7 parallel runs × 4 physical cores, one hardware thread per core, slots within one socket; 4 cores are left to the system, validator and harness. 1,000 runs take about 24 hours: E3 ≈ 51 h; E5, F and OOD ≈ 314 h (13 days) |
| Software | Linux with bubblewrap, a systemd user session with lingering, g++ 13.3.0, Python 3; Claude Code is not needed. Another g++ is accepted only with `IHTP_ALLOW_GXX=1` and recorded in `run.log` |
| Memory | runs are capped at 8 GB; the solvers measured so far use under 10 MB |
| Configuration | `harness/server_setup.sh` writes the slots to `work/eval_slots.txt`: 4 physical cores per slot, one hardware thread per core, the first 4 cores left to the system (15 slots on 64 cores). `config/versions.txt` keeps the laptop slot as fallback |

Each run takes about 610 s: the 600 s limit, the kill margin and validation. All parts use the same slot layout, so every run sees the same parallel load. Every part can be resumed; an interrupted run is redone, never reused.

## Harness changes

| Change | For |
|---|---|
| `build_versions.sh` (done for E3): build every version in `solver_versions/` with `build_solver` (`harness/common.sh`); `build_general.sh` (done): the same for every first-parent commit of every G session, cloned from `sessions/gNN/solver.bundle` (versions gNN-v01, v02, …) | E3, E5 |
| `evaluate.py --pairs <csv>` (done): (solver, instance) pairs through the existing slot scheduler, records and resume | E3, E4, E5, F |
| `check_eval_env` and `eval_slots` in `common.sh`, `server_setup.sh`, `run_e3.sh` (done): server checks without Claude Code, slot layout, E3 runner | all server runs |
| `run_analysis.sh <kind> <id>` (done): analysis prompt, inputs, 30 min, $5 cap; `transcript_text.py` (done) renders a session log | A1, A2, L |
| `run_session.sh --general <gNN>` (done): general prompt, reference files from `general_reference/` (built by `make_general_reference.py`), 4 h, $40 cap; `--general --smoke` for the check; `run_queue.sh` accepts any list of g01–g10 (e.g. `g01 g02` now, `g03` later) and gives each the full cap; one session or evaluation at a time per machine (`work/eval.lock`) | G |
| `check_analysis.py` (done): render the codebook, check and merge the analysis CSVs | A1–A3, L |
| `timeline.py`: per session commits, test runs and reverts with timestamps, from `sessions/<f>/claude_logs` and `solver.bundle` (reuses the parser in `harness/progress.py`) | A3, E3 |
| `run_e4.sh` (done): final-solver choice from E3 seed 1, then the 870 off-diagonal pairs | E4 |
| `run_e5.sh` (done): build all G commits, choose the final generalists in rounds of seed-1 runs (`select_general.py`), then the remaining seeds; `--smoke` runs the ten last commits on 3 instances for 10 s | E5 |
| `pin_claude.sh` (done): install the pinned Claude Code release outside the auto-updater's folder | A1, A2, L, G |
| `spec_test.py` (done): permutation test of specialisation on the E4 table | Spec |
| `run_session.sh --control <cNN>` and `prompts/control_prompt.md`: the G session without `reference/`; `run_queue.sh` accepts c01–c10 | C |
| `build_general.sh`, `select_general.py`, `run_e5.sh`: the same for c01–c10 | E5 |
| `run_recall.sh`, `prompts/recall/`: one sandboxed session per question with all tools denied | R |
| `run_analysis.sh ag gNN`, `prompts/analysis_ag.md` | AG |
| similarity script around JPlag or an equivalent tool | Sim |
| `run_ood.sh`: OOD pairs through `evaluate.py --pairs` | OOD |
| `analyze.py`: E3 trajectories, A3 effect table with Holm correction and A12, agreement figures, E4 heatmap, E5 comparisons, F ranking and gaps, OOD | all |

**Checks before the full runs:**
- all 212 versions build (a version that fails is a result, not something to fix);
- `evaluate.py --pairs` dry run with a 10 s limit on 3 pairs;
- an analysis-session pilot on i30 and on one paper, with the CSV validated and a sample checked;
- a smoke run of `--general` before the 10 sessions;
- before E5 (done 7 Nov 2026), a code check of the last commit of every G session. Each is one source file. There is no embedded data and no branch on the instance's name, size or entity names; instance names appear only in comments that credit reference solvers. The settings the agents read from environment variables take their defaults in evaluation runs, which start with an empty environment (`run_one.sh`, `--clearenv`). The manual review of the chosen final generalists follows E5's selection;
- `run_e5.sh --smoke` and a test of the walk-back in `select_general.py` with made-up seed-1 records;
- `analyze.py` still reproduces the published finalist ranks.

## Paper outputs (`results/summary/`)

| Output | From |
|---|---|
| Sessions: time, commits, tokens, cost | development sessions |
| Solver taxonomy, within and across sessions | A1, A2 |
| Published vs LLM methods | L |
| Cost trajectory per version for each session | E3 |
| Change type × improved / no effect / worse | A3 |
| What the model remembers, crossed with what it built | R, A2, L |
| Code similarity to published code and between the agent's solvers | Sim |
| Specialist × instance gap heatmap | E4 |
| Specialisation test | Spec |
| What the generalists took from the specialists | AG |
| Generalists vs specialists, i22 and controls on the public instances | E5 |
| Gap to the best known scores and ranking on the hidden instances against the finalists and MNSA | F |
| Results on the small and long-horizon instances | OOD |

## Deviations from the earlier plan

This plan replaces the version of 23 October 2026. The changes:
- **Intermediate commits are evaluated (E3).** Before, only the final solvers were run.
- **New steps.** The analyses A1–A3 and L were added, as was the generalisation step G with its evaluation E5.
- **Hidden instances later.** They are used only in F, and for the generalists plus one specialist instead of all 30 specialists.
- **Selection runs.** These now come from E3 on the server, not from runs on the development machine. The extra 600 s runs of the i30 and i01 solvers on the laptop are kept for reference and not used in the results.

### Refinement of 8 November 2026

- **Research questions.** RQ1–RQ6 were defined, and the study definition in README.md was rewritten around from-scratch algorithm design.
- **New experiments.** R (what the model remembers), C (10 control sessions), AG (what the generalists took from the specialists), Sim (code similarity), Spec (specialisation test) and OOD (small and long-horizon instances).
- **E5 and F extended.** Both now include the 10 control solvers. F has a main generalist chosen in E5 and an analysis plan committed before it starts.
- **Two main measures.** The gap to the best known scores (snapshot of 29 Oct 2026) stands next to the ranking against the finalists, and MNSA's published results are added as the reference after the competition.
- **A3.** Holm correction and A12 effect sizes are added.

### During the generalisation sessions (4–7 Nov 2026)

- **Kernel update between g02 and g03.** The laptop was rebooted on 5 Nov at 18:14 and came back on Linux 7.0.0-42 (g01 and g02 ran on 7.0.0-38). g++ 13.3.0, Claude Code 2.1.306, the sandbox and all settings are unchanged.
- **g06 was run twice.** The first attempt (6 Nov 06:20) was stopped after 37 minutes when one of the agent's own test programs grew to 10.3 GB and exceeded the 10 GB session memory cap: the out-of-memory killer ended the program and systemd then stopped the whole session, as happened to the first i06 specialist attempt. The attempt is kept in `sessions/_aborted/g06-20261106-0620/`, and g06 is rerun from scratch with the same prompt and settings. A second attempt that started automatically after g10 (6 Nov 19:51) was stopped by the experimenter after 3.5 minutes and is kept in `sessions/_aborted/g06-20261106-1951/`. The rerun on 7 Nov (15:02–18:20, after a reboot, same kernel 7.0.0-42 as g03–g10) completed: 198 min, 6 commits, $9.14, peak memory 0.7 GB. It is the g06 of the study.

### During the analysis sessions (24 Oct 2026)

- **Threading may take several codes.** The A1 session for i27 coded two versions as `portfolio;cooperative`: their threads run different settings and also share solutions. The codebook allowed one code, so the output failed the check. The codebook was changed to allow several threading codes after all sessions had run, and i27's output was kept unchanged. All sessions were told to pick a single threading code, so a second threading feature may be missing in other codings; A2 checks the final solvers' code.
- **One paper session was run three times.** `thesis_metaheuristics_es` failed twice before doing anything (connection dropped on the first API request, $0). The cause was the harness: the proxy's Unix socket path for this key was 108 characters, above the Linux limit, so the proxy never started. `run_analysis.sh` now puts the socket in a short temporary directory and stops if the proxy does not start. The two failed attempts are in `analysis/_aborted/` with notes; the third ran normally with the same prompt and codebook.
- **`unknown` added for paper codings.** The `memetic` paper (4 pages) does not state its acceptance rule, cooling, restarts, constraint handling, evaluation or threading; its session wrote `unknown`, which was not a code. `unknown` was added to every method field after the paper sessions had run, and the coding was kept unchanged.
- **Repeats use the original codebook.** The 5 A1 repeats (i03, i06, i10, i19, i24, drawn with `random.Random(20261024).sample`) are run with the codebook the original sessions saw (`prompts/codebook_v1.json`, set with `IHTP_CODEBOOK`), so that the agreement figures (`harness/agreement.py`) are not affected by the two changes above. Every analysis record keeps the codebook its session saw (`codebook.md`).
