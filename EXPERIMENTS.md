# Experiment plan

This plan defines the experiments and analyses for the paper. The study definition and the development protocol are in [README.md](README.md).

The paper's contribution is not the solvers. They were written by Claude Code with Claude Opus 5.5. The contribution is the study of *how* the agent designs and improves solvers, how good the result is, and how it compares with published methods.

**Rule for the instances.** Every experiment and analysis uses only the 30 public instances (i01–i30). The 30 hidden instances (m01–m30) are used once, in the final evaluation F.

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
| E5 | to start on the server (`git pull`, then `run_e5.sh`); about 3 days |
| Everything else | planned |

## Overview

| ID | Question | Design | Runs | Time |
|---|---|---|---|---|
| A1 | What kind of solver is built within one session? | One Claude Code analysis session per development session (30). Each reads the session's versions and transcript, codes every version with the codebook, and describes how the solver evolved from v01 to the final version | – | 30 analysis sessions |
| A2 | What kind of solver is built across the 30 instances? | One analysis session over the 30 A1 outputs and the 30 final solvers: compare, group, summarise | – | 1 analysis session |
| A3 | Which changes worked and which did not? | The A1 sessions label each of the 182 version-to-version changes, and the attempts the agent tried but did not commit or reverted. The effect of each change is computed by script from E3 | – | inside A1 |
| L | How did published work solve the problem, and did the LLM use the same methods? | One analysis session per paper (21 PDFs) codes its method with the same codebook. A synthesis session then compares the published methods with the LLM's | – | 22 analysis sessions |
| E3 | In which iteration were the best scores found? | All 212 versions on their own focus instance, 10 seeds each | 2,120 | ~51 h server |
| E4 | How do the specialists do on the other public instances? | 30 final solvers × 30 public instances × 10 seeds. The diagonal is reused from E3 | 8,700 | ~211 h server |
| G | Can the agent generalise? | 10 Claude Code sessions, 4 h each, identical prompt. Input: the 30 specialist sources and the E4 score table. Task: combine the specialists' ideas and code into one solver with the lowest possible cost on all 30 public instances that also generalises to unseen instances | 10 sessions | ~40 h laptop |
| E5 | How good are the generalists? | 10 generalists × 30 public instances × 10 seeds | 3,000 | ~73 h server |
| F | Final evaluation on unseen instances | 10 generalists plus the best specialist (best mean rank in E4) × 30 hidden instances × 10 seeds, ranked against the 5 IHTC-2024 finalists | 3,300 | ~80 h server |

**Order:**
1. L, A1 and E3 start right away. A2 follows A1, and the A3 effect table needs E3.
2. E4 follows E3.
3. G needs the E4 score table.
4. E5 follows G.
5. F comes last.

The total is about 414 server hours (17 days, with 7 parallel runs on the server's 32 physical cores), 40 laptop hours for G, and 10–20 laptop hours for the analysis sessions. E4 keeps 10 seeds on every pair (decided 24 Oct 2026), for consistency with E3, E5 and F.

## Run conditions (E3, E4, E5, F)

All runs follow the IHTC-2024 competition rules:
- 600 s wall-clock time per run, hard kill at 605 s;
- at most 4 threads, each run pinned to its own 4 cores;
- seeds 1–10;
- the build command from the session prompt;
- every solution checked by the official validator.

A run is feasible when the validator reports 0 violations. Measured per run: feasibility, cost, wall time, peak threads and peak memory (`harness/run_one.sh`).

## Analysis sessions (A1, A2, A3, L)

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

For each pair of consecutive versions of a session, the effect is the difference in median cost on the focus instance over seeds 1–10, from E3, tested with a two-sided Mann–Whitney test on the 10 vs 10 runs. A change counts as *improved* or *worse* at p < 0.05, otherwise as *no effect*. A version that is infeasible on some seeds is compared on its feasibility rate first. The result is a table of change type × improved / no effect / worse.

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
  2. Which published ingredients the LLM used and which it never used (for example MIP or CP parts, decomposition, large neighbourhood search). Also which LLM ingredients do not appear in the literature.
  3. For moves, weights and parameter values that are distinctive to a single paper, whether a solver reproduces them closely.
- **Contamination.** The agent had no internet. Opus 5.5's training data (cutoff June 2026) probably includes the IHTC-2024 papers and the open-source finalist code. Comparison step 3 is evidence on whether the agent recalled specific published designs or wrote a generic method. The paper reports this as a limitation either way.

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
- the mean rank of each specialist over the 30 instances, which picks the best specialist for F.

The E4 score table is the input of G.

## G: generalisation sessions

The 30 specialist sessions *intensified*: each tuned a solver on one instance. G tests *generalisation*: one solver for all instances, built from the 30 specialists.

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

## E5: generalists on the public instances

The 10 generalists each run on all 30 public instances with seeds 1–10.

`harness/run_e5.sh` (resumable) writes `results/e5/`:
- `builds.csv`: every commit of the 10 sessions, built as in the session (90 versions, all build on the laptop);
- the selection rounds: round 1 runs seed 1 of each session's last commit on all 30 instances. A session whose candidate is infeasible on any instance goes back one version, which runs seed 1 on all 30 in the next round. Each step back adds 30 runs to the 3,000;
- `finals.csv`: the chosen version per session and the versions passed over, with reasons; the final sources in `finals/gNN/`;
- seeds 2–10 of the final generalists, then `scores.csv` with all runs, including those of rejected candidates, under the solver name gNN-vKK.

Measures:
- the same statistics as E4;
- per instance, the generalist vs the specialist built for that instance: wins / ties / losses and a Wilcoxon signed-rank test over the 30 instance medians;
- the spread over the 10 replicates.

## F: final evaluation on the hidden instances

The 10 generalists and the best specialist from E4 each run on the 30 hidden instances with seeds 1–10.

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
- the best run per hidden instance compared with the best result under the rules, reported as best of 110 runs against each finalist's 10.

**Limitation.** The finalists ran on the organisers' hardware, our solvers on the study's server. A difference in machine speed shifts costs, so the ranking is an approximation. No calibration run is planned.

## Server

| Item | Setting |
|---|---|
| Cores | 64 hardware threads = 32 physical cores on 2 sockets (checked by `server_setup.sh`, 24 Oct 2026). 7 parallel runs × 4 physical cores, one hardware thread per core, slots within one socket; 4 cores are left to the system, validator and harness. The server times in this plan assume 15 runs and are therefore about ×2.1: E3 ≈ 51 h, all server parts ≈ 414 h (17 days) |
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
| `analyze.py`: E3 trajectories, A3 effect table, agreement figures, E4 heatmap, E5 comparisons, F ranking | all |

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
| Specialist × instance gap heatmap | E4 |
| Generalists vs specialists on the public instances | E5 |
| Ranking on the hidden instances against the finalists | F |

## Deviations from the earlier plan

This plan replaces the version of 23 October 2026. The changes:
- **Intermediate commits are evaluated (E3).** Before, only the final solvers were run.
- **New steps.** The analyses A1–A3 and L were added, as was the generalisation step G with its evaluation E5.
- **Hidden instances later.** They are used only in F, and for the generalists plus one specialist instead of all 30 specialists.
- **No calibration.** The SDU-IMADA calibration run was dropped.
- **Selection runs.** These now come from E3 on the server, not from runs on the development machine. The extra 600 s runs of the i30 and i01 solvers on the laptop are kept for reference and not used in the results.

### During the generalisation sessions (4–7 Nov 2026)

- **Kernel update between g02 and g03.** The laptop was rebooted on 5 Nov at 18:14 and came back on Linux 7.0.0-42 (g01 and g02 ran on 7.0.0-38). g++ 13.3.0, Claude Code 2.1.306, the sandbox and all settings are unchanged.
- **g06 was run twice.** The first attempt (6 Nov 06:20) was stopped after 37 minutes when one of the agent's own test programs grew to 10.3 GB and exceeded the 10 GB session memory cap: the out-of-memory killer ended the program and systemd then stopped the whole session, as happened to the first i06 specialist attempt. The attempt is kept in `sessions/_aborted/g06-20261106-0620/`, and g06 is rerun from scratch with the same prompt and settings. A second attempt that started automatically after g10 (6 Nov 19:51) was stopped by the experimenter after 3.5 minutes and is kept in `sessions/_aborted/g06-20261106-1951/`. The rerun on 7 Nov (15:02–18:20, after a reboot, same kernel 7.0.0-42 as g03–g10) completed: 198 min, 6 commits, $9.14, peak memory 0.7 GB. It is the g06 of the study.

### During the analysis sessions (24 Oct 2026)

- **Threading may take several codes.** The A1 session for i27 coded two versions as `portfolio;cooperative`: their threads run different settings and also share solutions. The codebook allowed one code, so the output failed the check. The codebook was changed to allow several threading codes after all sessions had run, and i27's output was kept unchanged. All sessions were told to pick a single threading code, so a second threading feature may be missing in other codings; A2 checks the final solvers' code.
- **One paper session was run three times.** `thesis_metaheuristics_es` failed twice before doing anything (connection dropped on the first API request, $0). The cause was the harness: the proxy's Unix socket path for this key was 108 characters, above the Linux limit, so the proxy never started. `run_analysis.sh` now puts the socket in a short temporary directory and stops if the proxy does not start. The two failed attempts are in `analysis/_aborted/` with notes; the third ran normally with the same prompt and codebook.
- **`unknown` added for paper codings.** The `memetic` paper (4 pages) does not state its acceptance rule, cooling, restarts, constraint handling, evaluation or threading; its session wrote `unknown`, which was not a code. `unknown` was added to every method field after the paper sessions had run, and the coding was kept unchanged.
- **Repeats use the original codebook.** The 5 A1 repeats (i03, i06, i10, i19, i24, drawn with `random.Random(20261024).sample`) are run with the codebook the original sessions saw (`prompts/codebook_v1.json`, set with `IHTP_CODEBOOK`), so that the agreement figures (`harness/agreement.py`) are not affected by the two changes above. Every analysis record keeps the codebook its session saw (`codebook.md`).
