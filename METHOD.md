# How the solvers were created and improved

This document describes how the 40 IHTP solvers in this repository came about: the setting the agent worked in, what it did during a session, what counts as a version and as the final solver, and how the solvers are measured. Sections 1 and 2 are about the 30 specialist sessions, section 4 about the 10 generalist sessions. The experiment built on them is in [EXPERIMENTS.md](EXPERIMENTS.md); the full set-up (sandbox, data sources, deviations) is in [README.md](README.md).

The solvers are not the contribution of this study. They were written entirely by the agent. The study is about what the agent wrote: which methods it chose without being told, whether a solver built on one instance is specialised to it, and whether a second stage can merge 30 specialised solvers into a better general one.

## 1. Setting

| Item | Value |
|---|---|
| Agent | Claude Code 2.1.306, headless bare mode (`--bare -p`), tools Bash, Edit and Read; WebSearch and WebFetch denied |
| Model | Claude Opus 5.5 (`claude-opus-5-5`), effort `high`; refusal fallback to another model turned off |
| Machine | AMD Ryzen 5 5600H laptop; the session is pinned to 4 physical cores and capped at 10 GB of memory |
| Network | none, except HTTPS to `api.anthropic.com` through a logging proxy |
| Time | 1 hour of wall-clock time per session, including the agent's own test runs; the session is stopped without warning at the end |
| Budget | a spending cap per session (`--max-budget-usd`), never reached |
| Workspace | the official problem description (PDF), the 30 public instances i01–i30, the official validator source and `json.hpp`, and an empty git repository `solver/` |
| Not available | the hidden instances, published solutions, papers on the problem, other teams' code, the best known scores |

There is one session per public instance (its *focus instance*), 30 in total. Each session starts from an empty repository; no session sees another session's code.

### The prompt

Every session gets the same prompt ([prompts/session_prompt.md](prompts/session_prompt.md)); only the focus instance and the clock times differ. In full, for i01:

> You are designing a C++ solver for the Integrated Healthcare Timetabling Problem (IHTP) from the IHTC-2024 competition. Your goal is the lowest possible cost on feasible solutions.
>
> Workspace (current directory):
> - `problem/ihtp_description.pdf`: the official problem description.
> - `instances/i01.json` … `instances/i30.json`: the public instances.
> - `validator/IHTP_Validator.cc` and `include/json.hpp`: the official validator.
> - `solver/`: an empty git repository for your solver.
>
> Your focus instance is `instances/i01.json`. Analyze the problem and this instance first, then implement a solver and improve it. Check your solutions with the validator. You may test on the other public instances; the solver will later be evaluated on unseen instances of the same kind.
>
> Requirements:
> - The solver must build and run with exactly:
>   ```
>   g++ -O3 -std=c++20 -pthread -Iinclude solver/*.cpp -o solver/ihtp
>   ./solver/ihtp <instance.json> <solution.json> <time_limit_s> <seed>
>   ```
> - Use only the C++ standard library and `include/json.hpp`, and at most 4 threads.
> - Respect the time limit argument and write the best solution found before the limit is reached. Final runs use a 600-second limit.
> - Read the instance at runtime. Do not put solutions or instance-specific data in the code.
> - Commit working versions to the git repository in `solver/` regularly. Only committed code counts: the final solver is the last commit that builds and produces a feasible solution for `i01` in a 600-second run.
>
> You have one hour of wall-clock time in total, including your own test runs. The session started at 2026-10-21 23:54:11 CEST and is stopped at 2026-10-22 00:54:11 CEST without warning (check the time with `date`), so commit early and often. The machine gives you 4 CPU cores. You have no internet access.

**The prompt names no algorithm.** It does not mention simulated annealing, local search, MIP or any other method, and gives no hint on moves, parameters or data structures. Every design decision described below was the agent's own.

## 2. What the agent did in a session

The account below comes from the session logs (`sessions/iNN/claude_logs/`), which hold every tool call and its result with a timestamp. `harness/transcript_text.py sessions/iNN` renders one as readable Markdown.

### The common pattern

All 30 sessions follow the same broad cycle:

1. **Understand the problem** (first 1–2 minutes). The agent printed the structure and size of the focus instance and a few others with short Python one-liners, and read the cost and constraint code of the validator. **No session opened the problem description PDF**: in all 30 sessions the agent learned the rules and the cost function from `IHTP_Validator.cc`.
2. **Write a complete first solver in one step** (first commit after 2.8–6.9 minutes, median 3.2). The first version was a full solver of several hundred lines, written in one shell command, built, run for 10–20 seconds and checked with the validator before it was committed.
3. **Improve in short test-and-commit cycles** (until minute 19–49). Each cycle changes one aspect of the solver, rebuilds, runs short tests (typically 10–60 s, often with all 4 threads as independent searches) on the focus instance and sometimes on one or two other instances, compares the costs the solver prints, and commits if the agent judges the change an improvement. Changes judged worse are undone with `git checkout` or not committed.
4. **Tune through environment variables.** In 29 of 30 sessions the agent exposed parameters (temperatures, segment lengths, move shares, penalty weights) as environment variables read with `getenv`, so it could compare settings in one shell loop without rebuilding. The tuned values are written back as defaults.
5. **Check the full time limit.** In 26 of 30 sessions the agent started at least one 600-second run of a committed version, usually in the background while it kept working.
6. **Stop early and report.** Every session ended on the agent's own decision, after 37.5–51.8 minutes (median 46.2), with a written summary. None was stopped by the one-hour limit.

Some numbers on how the agent worked, over the 30 sessions:

| Measure | Min | Median | Max | Total |
|---|---|---|---|---|
| Session length (min) | 37.5 | 46.2 | 51.8 | 1,358 |
| Commits (= versions) | 5 | 7 | 10 | 212 |
| Minute of the first commit | 2.8 | 3.2 | 6.9 | |
| Minute of the last commit | 18.7 | 36.8 | 49.2 | |
| Tool calls | 34 | 48 | 73 | 1,482 |
| Solver test runs started | 10 | 19 | 27 | 596 |
| 600-second runs started | 0 | 1 | 3 | 35 |
| Explicit reverts (`git checkout`/`restore`/`reset`) | 0 | 0 | 2 | 12 |
| API cost (USD) | 1.13 | 1.60 | 2.20 | 49.58 |

Almost all tool calls (1,481 of 1,482) were Bash commands. The agent wrote and edited its C++ code from the shell, with here-documents for whole files and small Python scripts that replace one exact code fragment, and almost never used the Edit or Read tools. Over all sessions it used 64.8 M input tokens (62.3 M of them read from the prompt cache) and 1.23 M output tokens in 1,464 API calls. The model's reasoning is not recorded in the logs: thinking blocks are present but empty, so only its actions, tool results and final summaries are available. The test-run counts above are found by pattern matching on the commands and are approximate.

### Worked example: session i01

i01 is the smallest instance (28 patients, all optional, one surgeon, 14 days). The session ran 49 minutes and made 8 commits.

| Minute | What the agent did | Version |
|---|---|---|
| 0.5–1.6 | Printed the instance structure and sizes of i01 and six other instances; read the validator's cost and constraint code with `grep` and `sed`. | |
| 2.7 | Wrote the whole first solver in one command: an incremental cost model of patients and nurses, greedy construction, and simulated annealing over patient and nurse moves in 4 independent threads. Hard constraints that are hard to keep (capacity, gender mix, overtime) are penalised with large weights; the others are kept by construction. 10-second test: cost 4078, feasible. | v01 "SA solver v1" |
| 3.1–7.5 | Tested on six other instances (all feasible); exposed the start and end temperatures as environment variables and tried seven settings. | |
| 7.6 | Computed capacity bounds for i01: surgeon time 4,080 min against 6,300 min of requested surgery, so about 8 patients can never be scheduled. | |
| 7.9 | Added a move that swaps the complete assignments of two patients, and a ±1-day shift. 20 s: 3852. | v02 "swap moves" |
| 12.4 | Split the run into segments that restart from the best solution found by any thread, with a reheat. | v03 "segments with reheat from global best" |
| 17.3–19.4 | Tuned the penalty weights for hard constraints and the start temperature on i01 and i10; no clear gain, not committed. | |
| 19.6–25.1 | Added a nurse move that assigns one nurse to a patient's whole stay, and a short nurse-only polishing phase at the end. | v04 "patient-centric nurse move, polish" |
| 25.7–28.5 | Tuned the share of patient vs nurse moves (45 %, 70 %, 75 %, 85 %) on i01, i10 and i30; chose 75 %. | v05 "more patient moves" |
| 28.7–29.9 | Tried preferring operating theatres the surgeon already uses; worse on all three instances, **reverted** with `git checkout`. | |
| 30.1–34.2 | Compared short and long segments in 60-second runs; one long anneal won. | v06 "single long anneal" |
| 34.3–38.4 | Lowered the end temperature; started a 600-second run in the background. | v07 "T1=0.15" |
| 38.5–49.1 | Added a guard for patients without a valid admission window; the 600-second run of v07 finished at 3885, feasible. | v08 "guard for empty windows" (final) |

The agent's closing summary lists what it built, the structure of i01's cost (2,800 of 3,885 is unavoidable unscheduled optional patients) and four changes it tried and dropped. It also notes that the 600-second result was no better than its 60-second tests.

### Which methods the agent chose

The method was the agent's choice in every session. Every version of every specialist was coded with a fixed codebook (`prompts/codebook.json`): construction, moves, search framework, acceptance rule, cooling, restarts, handling of hard constraints, threading and other features. The coding was done by Claude Code in separate analysis sessions, one per development session, which saw the code and the session log but no measured score (`analysis/a1/`, merged in `results/analysis/`); a further session compared the 30 final solvers (`analysis/a2/`). Five of the 30 codings were repeated to measure agreement, and a person checks a random 20%.

According to these codings, all 30 final specialists are simulated annealing with Metropolis acceptance, a time-based cooling schedule, incremental evaluation of moves and 4 threads. None uses tabu search, MIP, constraint programming or another exact method. They differ mainly in how the 4 threads share solutions and in whether the temperature is restarted. The first committed version is already a complete multi-threaded simulated annealing in every session; later commits add moves, tune parameters and add sharing between threads.

## 3. Versions and the final solver

- **Version.** Every commit in a session's solver repository is a version. The harness saves the full repository history as a git bundle (`sessions/<session>/solver.bundle`). The 212 commits of the specialist sessions are extracted to `solver_versions/iNN/vKK.cpp` (each solver is one file), with their commit hash, time and message in [solver_versions/versions.csv](solver_versions/versions.csv). The versions of a generalist session are the commits of its repository, oldest first (90 in total). All 302 versions are listed in `config/solver_versions.csv`.
- **Final solver.** As the prompts state, the last commit that builds and produces a feasible solution in a 600-second run with seed 1: on the focus instance for a specialist, on all 30 public instances for a generalist. The candidates are the last commits (`config/solvers.csv`). The rule is decided by the first block of the experiment, the seed-1 runs on the public instances; a candidate that fails is replaced by the commit before it. The confirmed solvers are in `config/solvers_final.csv`.
- **Build and run.** Solvers are built with the command of the session (`g++ -O3 -std=c++20 -pthread -Iinclude solver/*.cpp`) in a network-less sandbox, and run under the competition rules: 600 s, 4 threads, the given seed, one run per 4 dedicated cores, validated with the official validator.

## 4. Generalist sessions

Each specialist session worked on one instance for one hour. In the second stage the agent is asked to consolidate: to build one general solver from the 30 specialists.

| Item | Value |
|---|---|
| Sessions | 10 (g01–g10), all with the identical prompt ([prompts/general_prompt.md](prompts/general_prompt.md)); only the clock times differ |
| Agent, model, sandbox, cores, memory cap | as in the specialist sessions |
| Time | 4 hours of wall-clock time per session, stopped without warning at the end |
| Budget | a spending cap of $40 per session, never reached |
| Workspace | the specialist workspace, plus `reference/solvers/i01.cpp … i30.cpp` (the 30 final specialists) and `reference/scores.csv` |
| Not available | as in the specialist sessions |

**The score table.** `reference/scores.csv` holds 9,000 measured runs of the specialists: each of the 30 on each of the 30 public instances with seeds 1–10, 600 seconds and 4 threads, with feasibility and cost. These runs were made in October and November 2026 on an earlier evaluation server (Dell PowerEdge R740, 2 × Intel Xeon Gold 6130). They are part of what the generalist sessions were given. They are not results of this study: all reported runs come from the experiment in [EXPERIMENTS.md](EXPERIMENTS.md). The table and the reference solvers are in `general_reference/`.

**The prompt.** Its task and goal paragraphs, in full:

> Task: build your solver by combining the ideas and code of the reference solvers. Each of them was tuned on a single instance, and the measured results show that they are strong on some instances and weaker on others. Study how they work and where each one does well, and bring the parts that make them strong together in one solver. You may reuse, combine and change any of their code. Check your solutions with the validator.
>
> Goal: the lowest possible cost on feasible solutions on all 30 public instances. The solver will then be evaluated on unseen instances of the same kind, so it must also generalise: it must not depend on which instance it is given, and its design and settings should work across instances of different size and structure, not fit particular public instances.

The build, run and commit requirements are those of the specialist prompt, with two differences: instance-specific settings selected by instance name are also forbidden, and the final solver is the last commit that is feasible on all 30 public instances. Like the specialist prompt, it names no algorithm and gives no best known score.

**The sessions in numbers.**

| Measure | Min | Median | Max | Total |
|---|---|---|---|---|
| Session length (min) | 171.4 | 196.7 | 210.7 | 1,931 |
| Commits (= versions) | 5 | 8 | 16 | 90 |
| Tool calls | 71 | 164 | 204 | 1,442 |
| Lines of the final source file | 626 | 739 | 914 | |
| API cost (USD) | 5.20 | 7.84 | 14.20 | 88.37 |

Every session ended on the agent's own decision before the four-hour limit. Of the 1,442 tool calls, 1,421 were Bash commands and 21 were file reads. Each final generalist is a single C++ source file. The ten sessions used 143.1 M input tokens read from the prompt cache, 9.0 M written to it and 0.73 M output tokens in 1,422 API calls. Two interrupted attempts of g06 are listed in [README.md](README.md#deviations-during-the-development-sessions).

The ten sessions share one prompt and one input, so they are also the study's repeated runs of the same task: their spread shows how much the outcome of a session varies.

## 5. How the solvers are measured

| Question | Data |
|---|---|
| What does the agent build when the prompt names no method? | The code and session logs, coded with the fixed codebook (section 2) |
| Does a specialist do better on its focus instance than its general strength predicts? | 30 specialists × 30 public instances × 10 seeds |
| Are the generalists better than the specialists they were built from? | 40 solvers × 60 instances × 10 seeds |
| How much does the outcome vary between identical sessions? | The 10 generalists |
| Do the solvers hold up on instances the agent never saw? | Each solver on the public against the hidden instances |
| How close are the solvers to the state of the art? | Hidden instances: the five IHTC-2024 finalists and the best known scores |

All six are answered from one experiment, in which every final solver runs on every public and hidden instance ([EXPERIMENTS.md](EXPERIMENTS.md)).

The agent's own test results inside a session are short runs on the laptop and serve only as the agent's evidence for its decisions. All reported scores come from the separate, controlled runs of the experiment.

## 6. Deviations and limitations

- **Deviations.** Interrupted or rerun sessions (i28 twice, i26, i06, g06 twice) and the changes made after the first session are listed in [README.md](README.md#deviations-during-the-development-sessions). The evaluation servers use the g++ of their system instead of the g++ 13.3.0 of the sessions; the version is recorded with every build.
- **Training data.** The agent had no internet, but Opus 5.5's training data (cutoff June 2026) probably includes the IHTC-2024 papers and open-source finalist code. The study describes what the agent produces in this setting and does not claim that it invented its methods.
- **One model, one prompt per kind of session.** All sessions use one model and effort level. The 30 specialist sessions each ran once. The 10 generalist sessions are repeated runs of one task and give an estimate of how much outcomes vary between sessions.
- **No control for the second stage.** A generalist had four hours instead of one, the 30 specialists and their scores as input, and a different goal. There are no sessions that separate these three differences.
- **The agent's reasoning is not visible.** Its reasons for a change are taken from what it wrote and did (commit messages, comments, the closing summary), not from hidden thinking.
- **The same model coded its own solvers.** The codings of section 2 come from analysis sessions with the same model. The repeated codings and the human check of 20% are the safeguards.
