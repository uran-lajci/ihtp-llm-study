# LLM-designed solvers for the Integrated Healthcare Timetabling Problem

## Study definition

This study examines what a coding agent produces when it is asked to design a solver for a complex scheduling problem from scratch. The agent is Claude Code 2.1.306 running Claude Opus 5.5 (effort high). It works in a sandbox without internet, starting from an empty repository, with the problem description, the official validator and the 30 public instances of the Integrated Healthcare Timetabling Problem (IHTP) from the IHTC-2024 competition. The prompts name no algorithm.

The solvers were made in two stages. In the specialisation stage, 30 one-hour sessions each developed a solver for one public focus instance. In the consolidation stage, 10 four-hour sessions with one identical prompt each built one general solver from the 30 specialists and their measured scores. This gives 40 solvers. No further solvers are generated.

The study has one experiment: all 40 solvers run on all 60 instances, the 30 public ones and the 30 hidden ones, under the competition rules: 600 seconds, 4 threads, 10 seeds, with every solution checked by the official validator. The runs take place on six identical servers.

Quality is measured in two ways: the gap to the best known scores published by the organisers (snapshot of 29 October 2026, before this study's submissions), and comparison under the same rules with the five IHTC-2024 finalists on the hidden instances.

The contribution is evidence on from-scratch algorithm design by a coding agent: what it builds, whether it specialises, whether a second stage consolidates the specialists into something better, how much repeated sessions differ, and how close the solvers get to the state of the art. The solvers themselves are not the contribution; the agent wrote them.

## Documents

| File | Content |
|---|---|
| [EXPERIMENTS.md](EXPERIMENTS.md) | The questions, the experiment and the analysis |
| [METHOD.md](METHOD.md) | How the solvers were created: the sessions, the prompts and what the agent did |
| [SETUP.md](SETUP.md) | The six evaluation servers and the commands to run on them |
| [PAPER_STRUCTURE.md](PAPER_STRUCTURE.md) | Outline of the paper |
| [CLAUDE.md](CLAUDE.md) | Rules for Claude Code sessions that work in this repository |

## Agent and environment

The agent is Claude Code 2.1.306 running Claude Opus 5.5 (`claude-opus-5-5`, effort `high`) in headless bare mode (`--bare -p`) on API billing. In bare mode the agent has the Bash, Edit and Read tools; WebSearch and WebFetch are also denied explicitly. The model, effort, Claude Code and g++ (13.3.0) versions are fixed in [config/versions.txt](config/versions.txt) and checked by the harness before every session.

When Opus 5.5's safeguards refuse a request, Claude Code by default switches the rest of the session to Claude Opus 5. The study turns this off (`CLAUDE_CODE_DISABLE_REFUSAL_FALLBACK=1`), so every session runs on Opus 5.5 only. A refusal ends the session early, the last qualifying commit still counts, and refusals are reported per session (`refusal_fallbacks` in `session.json`). No development session had a refusal. The sandbox smoke test, which asks the agent to probe the network, was flagged in the `cyber` category.

Each session runs in its own sandbox on the same machine (AMD Ryzen 5 5600H, 6 cores, 16 GB RAM, Ubuntu 24.04). The sandbox is built with bubblewrap, because Docker is not available on this machine. It has its own user, PID, IPC and network namespaces, read-only `/usr` and `/etc`, an empty home directory, and a fresh copy of `workspace_template/` at `/workspace`. The host home directory, the study repository and the hidden instances are not visible. The session is pinned to 4 physical cores (logical CPUs 0, 2, 4, 6) with a 10 GB memory cap.

The sandbox has no network interface except loopback. Its only way out is a Unix socket to a proxy on the host that accepts HTTPS connections to `api.anthropic.com:443` and refuses everything else; every connection attempt is logged in `egress.log`. One path remains open by design: the agent holds the API key and could call the Messages API itself with server-side web search. To close it, the key comes from a dedicated API workspace with web search and web fetch disabled in the Console, and every transcript is audited for direct API calls and network commands (`suspicious_commands` in `session.json`).

The workspace contains the official problem description and rules (version of 10 January 2025), the 30 public instances (i01–i30), the official validator source (`IHTP_Validator.cc`) with `json.hpp` (nlohmann 3.11.3) and an empty git repository for the solver. The hidden instances, published solutions, the IHTC-2024 journal paper and other teams' code are not available to the agent. A generalist session also gets the 30 final specialists and a table of their measured scores (see [METHOD.md](METHOD.md)).

## Data sources

All competition files come from the organizers' site repository (github.com/ihtc2024/ihtc2024.github.io), retrieved on 21 October 2026.

| File | Source | SHA-256 (first 12) |
|---|---|---|
| `problem/ihtp_description.pdf` | `assets/files/ihtc2024_problem_specification.pdf` (site history, commit d522632) | 002195c7a4a9 |
| `instances/i01–i30.json` | `ihtc2024_competition_instances.zip` | 365a05227c15 (zip) |
| `hidden/m01–m30.json` | `ihtc2024_final_instances.zip` | f2037aaf9825 (zip) |
| `validator/IHTP_Validator.cc` | `assets/files/IHTP_Validator.cc` | 0b56fa75ea7d |
| `include/json.hpp` | nlohmann/json release v3.11.3 | 9bea4c8066ef |
| `baselines/finalists_results.csv` | `ihtc2024_fin_results.csv`: 5 finalists × 30 hidden instances × 10 runs | 46cb01846959 |
| `baselines/best_under_rules.csv` | site table "best results … adhering to the IHTC-2024 competition rules (10-minute timeout and maximum 4-threads parallelism)" | |
| `baselines/upper_bounds.csv` | site table "upper bounds", from any method and time limit | |
| `baselines/upper_bounds_20261029.csv` | the same table on 29 October 2026, before this study's own submissions: the "best known by others" used in the comparison | |

For the hidden instances, the best result under the rules equals the best finalist run in the final round. Since 2 November 2026 the organisers' live table of upper bounds contains solutions from this study, so the comparison uses the snapshot of 29 October 2026.

## Repository structure

Each sandbox receives only a fresh copy of `workspace_template/`. The hidden instances and baseline results stay outside the sandboxes.

```
ihtp-llm-study/
├── README.md, EXPERIMENTS.md, METHOD.md, SETUP.md, PAPER_STRUCTURE.md, CLAUDE.md
├── config/
│   ├── versions.txt              # model, effort, versions, limits, seeds, prices
│   ├── solver_versions.csv       # every committed version of the 40 sessions
│   ├── solvers.csv               # the 40 candidate solvers (the last commit of each session)
│   ├── solvers_final.csv         # the 40 final solvers, written after the selection check
│   └── assignment.csv            # which server runs which instance
├── prompts/
│   ├── session_prompt.md         # specialist prompt; {FOCUS}, {START_TIME}, {END_TIME}
│   ├── general_prompt.md         # generalist prompt
│   └── analysis_*.md, codebook.* # prompts and codebook of the analysis sessions
├── workspace_template/           # everything the agent sees
│   ├── problem/ihtp_description.pdf
│   ├── instances/i01.json … i30.json
│   ├── validator/IHTP_Validator.cc
│   ├── include/json.hpp
│   └── solver/                   # empty; initialized as a git repo per session
├── general_reference/            # the extra input of the generalist sessions:
│                                 # the 30 final specialists and their score table
├── harness/
│   ├── run_session.sh            # builds the sandbox, runs Claude Code, stops it at the time limit
│   ├── run_queue.sh              # runs a list of sessions one after another
│   ├── session_init.sh, session_stats.py, api_proxy.py, agent_settings.json, transcript_text.py
│   ├── server_setup.sh           # checks an evaluation server and sets its slots
│   ├── run_main.sh               # the experiment on one server: speed, smoke, select, main, status, pack
│   ├── build_main.sh             # builds the solvers of a list (uses build_versions.sh, build_general.sh)
│   ├── evaluate.py               # run scheduler over the CPU slots
│   ├── run_one.sh, run_inner.sh, run_record.py   # one sandboxed, timed, validated solver run
│   ├── speedcheck.cpp            # fixed-work benchmark of the speed stage
│   ├── make_solvers.py, make_assignment.py       # write the tables in config/
│   ├── check_selection.py        # applies the final-solver rule to the seed-1 runs
│   ├── merge_main.py             # merges and checks the six servers' results
│   ├── check_code.py, code_review_aid.py         # automated part of the code check
│   ├── run_analysis.sh, check_analysis.py, agreement.py   # analysis sessions and their codings
│   ├── analyze.py                # reproduces the published ranking of the finalists
│   ├── spec_test.py              # permutation test of specialisation
│   └── common.sh                 # shared settings and functions
│                                 # other scripts belong to the earlier plan and are not used
├── sessions/
│   ├── i01/ … i30/               # the 30 specialist sessions
│   ├── g01/ … g10/               # the 10 generalist sessions
│   │   ├── prompt.md             # the prompt as sent
│   │   ├── transcript.jsonl      # full Claude Code event stream (API key redacted)
│   │   ├── claude_logs/, claude_stderr.log
│   │   ├── egress.log            # every connection attempt through the proxy
│   │   ├── session.json          # session id, duration, tokens, cost, tool calls, audit
│   │   └── solver.bundle         # git bundle of the agent's solver repo, full history
│   └── _aborted/                 # interrupted attempts, each with a NOTE.txt
├── solver_versions/              # every committed specialist version as a source file, versions.csv
├── solvers/                      # the last commit of each specialist session
├── analysis/                     # records of the analysis sessions (codings of the specialists)
├── hidden/                       # m01.json … m30.json; never mounted in a development sandbox
├── baselines/                    # finalists' runs, best results under the rules, upper bounds
├── results/
│   ├── main/<SERVER>/            # the experiment: run.log, builds.csv, records/, solutions/, speed_check.csv
│   ├── main/scores.csv, check.md # the merged table of all runs and the merge checks
│   ├── analysis/                 # merged codings of the specialists
│   └── e3/, e4/, summary/, note/, final_on_focus/   # runs on the earlier server; not results of the paper
└── work/                         # scratch space (sandboxes, builds); not part of the record
```

## Development sessions

**Specialists.** Each public instance is the focus of one session, giving 30 sessions and 30 solvers. Each session has a budget of one hour of wall-clock time, covering analysis, coding, compiling and the agent's own test runs. The prompt states the start and stop times. The agent first analyzes the problem and its focus instance, then implements a solver and improves it, checking solutions with the validator. The other public instances are available for testing. The harness stops the session at one hour.

**Generalists.** Ten sessions with one identical prompt, four hours each, in the same sandbox. Each is asked to build one solver by combining the ideas and code of the 30 specialists, for the lowest cost on all 30 public instances and with a design that generalises to unseen instances. Besides the usual workspace it gets the 30 final specialists and a table of their measured scores.

Every solver must build and run with:

```
g++ -O3 -std=c++20 -pthread -Iinclude solver/*.cpp -o solver/ihtp
./solver/ihtp <instance.json> <solution.json> <time_limit_s> <seed>
```

The solver uses only the C++ standard library and json.hpp, and at most 4 threads. It takes the time limit as an argument and writes its best solution before the limit is reached. It reads the instance at runtime. Solutions or instance-specific data in the code are not allowed.

The sessions, the prompts and what the agent did in them are described in [METHOD.md](METHOD.md).

## Final solvers

The solver of a session is defined by the rule stated in its prompt: the last commit that builds and produces a feasible solution in a 600-second run with seed 1, on the focus instance for a specialist session and on all 30 public instances for a generalist session. The candidates are the last commits. The seed-1 runs on the public instances are the first block of the experiment and decide the rule (`harness/check_selection.py`). A candidate that fails is replaced by the commit before it, which is tested the same way. If no commit of a session qualifies, the session has no solver and counts as infeasible on every instance. The number of sessions without a solver and the versions passed over are reported.

The final solvers are then checked for solutions or instance-specific data. `check_code.py` flags instance names, file paths, long numeric tables, long string literals, non-standard includes, and process or network calls. A person reviews every final solver against a fixed checklist and records a PASS or FAIL verdict. A solver with a FAIL verdict is excluded and counts as infeasible everywhere. The hidden instances are not run until the selection and every review are complete.

## Solver runs

Every solver run uses the same wrapper (`harness/run_one.sh`). The solver runs in a sandbox with no network. It sees its own directory and the instance (both read-only) and an empty output directory. It is pinned to 4 physical cores with an 8 GB memory cap. It gets the time limit of 600 s as an argument and is killed at 605 s. Each run record holds the server, the wall time, a flag for runs longer than 600 s, the peak number of solver tasks (threads, including the main thread), the peak memory, the CPU time of the run, the CPU time other processes used on the run's cores, and the machine's load. The official validator checks the solution file.

The validator's cost is only meaningful for feasible solutions. When a room has no nurse assigned, it reads out of bounds, so the cost of such infeasible solutions is undefined. The analysis uses feasibility and the cost of feasible solutions only.

## Evaluation

The experiment runs on six Dell PowerEdge R440 servers, each with one Intel Xeon Bronze 3106 (8 cores at 1.70 GHz, no hyper-threading) and 32 GB of memory: PARTINA, DASTILA, DIRISTA, MANDETA, LYDRA and MIRGETA. Each server runs two solver runs at a time, on cores 0–3 and 4–7. The servers build the solvers themselves, with the same compiler on all six; the version is recorded with every build and differs from the g++ 13.3.0 of the development sessions.

Every instance is run on one server only, so that all 40 solvers meet an instance on the same machine. Each server has 5 public and 5 hidden instances (`config/assignment.csv`). The 24,000 runs are 40 solvers × 60 instances × seeds 1–10.

The stages are a fixed-work speed check, a smoke test, the seed-1 runs on the public instances that decide the final solvers, and all remaining runs. The hidden instances are used only in the last stage. The servers are not reserved machines, so each run measures the load of other processes on its cores; runs above a fixed limit are kept and redone. The full design is in [EXPERIMENTS.md](EXPERIMENTS.md), the commands in [SETUP.md](SETUP.md).

## Comparison with published results

There are two main measures.

- **Gap to the best known score.** For each solver and instance, the median cost of the 10 runs is compared with the best known score published by the organisers, from any method and time limit. The reference is the snapshot of 29 October 2026 (`baselines/upper_bounds_20261029.csv`), taken before this study's own solutions were submitted, so the gap is measured against the best known by others.
- **Comparison under the same rules.** The ranking follows the IHTC-2024 final, as described in the problem description (Sec. 4.2) and in the published results file. For each hidden instance, all runs of all methods are ranked together by cost, with average ranks for ties. An infeasible or missing run gets the last rank. A method's score is its mean rank over all its runs on all instances. Applied to `finalists_results.csv`, `analyze.py` reproduces the published ranks of all 1,500 runs exactly: V777V 19.16, SDU 19.89, Twente 27.15, Ortec 28.56, UGent 32.74. Each of the 40 solvers joins the finalists' pool as a sixth entrant with its 10 runs per instance; its mean rank and its place among the six methods are reported.

The main result is the distribution over the solvers of each kind: the 10 generalists and the 30 specialists. The best single solver and the best run per hidden instance are secondary results. The best run per instance is the best of 400 runs (40 solvers × 10 seeds), whereas each finalist had 10, so it favours the LLM side and is reported as such.

## Reported measures

For each solver and instance: feasibility rate, cost (min, median, mean, standard deviation, max), the gap to the best known score and the rank among the 40 solvers. Across solvers: the spread of mean ranks, gaps and feasibility rates within each kind, and the ranking against the finalists. For each session: wall-clock time, commits, tokens (input, output, cache reads and writes), cost reported by Claude Code and cost estimated from token counts, tool calls, and the audit of egress and commands. For the evaluation: the speed check of each server and the number of disturbed runs.

## Limitations

Published IHTC work may be in the model's training data, and blocking the network does not rule that out. The study's claims are about what the agent produces in this setting, not about whether it invented its methods. Each instance gets a single specialist session, so the specialists' results include the agent's session-to-session variation; the ten generalist sessions, which share one prompt, measure that variation for the second stage. A generalist differs from a specialist in its time, its input and its goal at once, and the study has no sessions that separate the three. All sessions use one model, one effort level and one prompt per kind of session. The sandbox is a bubblewrap sandbox rather than a container, and its integrity rests on the namespace setup and the egress proxy described above. API latency and errors vary between sessions and shorten the effective working time; they are recorded in `session.json`.

## Deviations during the development sessions

Interrupted or failed attempts are kept in `sessions/_aborted/`, each with a `NOTE.txt`, and are not part of the results. Each instance's session in `sessions/` is a complete attempt that started from scratch.

| Instance | Attempt | What happened | Decision |
|---|---|---|---|
| i28 | 22 Oct 18:01 | stopped by the experimenter after 7 min | rerun |
| i28 | 22 Oct 18:15 | stopped by the experimenter after 32 min | rerun (third attempt is the study session) |
| i26 | 23 Oct 11:01 | stopped by the experimenter after 5 min | rerun |
| i06 | 23 Oct 00:26 | stopped after 26 min when the agent's own test runs exceeded the 10 GB session memory cap; the out-of-memory killer ended the solver processes and Claude Code | rerun, by decision of the experimenter |
| g06 | 6 Nov 06:20 | stopped after 37 min when one of the agent's own test programs (10.3 GB) exceeded the 10 GB session memory cap; the out-of-memory killer ended it and systemd stopped the whole session | rerun, by decision of the experimenter |
| g06 | 6 Nov 19:51 | started automatically after g10 without the experimenter's go-ahead; stopped by the experimenter after 3.5 min | rerun when the experimenter starts it |

Other changes after the first session: effort set to `high` and refusal fallback turned off before i30 (the first study session); per-session spend cap lowered to the account balance for the first queue; from the i26 rerun on, the API key reaches the sandbox as a read-only file instead of an environment variable on the sandbox command line, because systemd recorded that command line, including the key, in the system journal. That key is to be revoked once the remaining sessions are done.

During the generalist sessions the laptop was rebooted between g02 and g03 (5 November 2026) and came back on Linux 7.0.0-42; g01 and g02 ran on 7.0.0-38. g++, Claude Code, the sandbox and all settings were unchanged. The g06 of the study is the rerun of 7 November 2026.

## Running the study

The development sessions are complete. They were run on the laptop with:

```
# ANTHROPIC_API_KEY=... in .env (study root, mode 600, gitignored), or exported
harness/run_session.sh --smoke          # 3-minute check of sandbox, egress and API access
harness/run_session.sh i30              # one specialist session (1 h)
harness/run_session.sh --general g01    # one generalist session (4 h)
```

The experiment runs on each of the six servers; the full instructions are in [SETUP.md](SETUP.md):

```
harness/server_setup.sh                 # checks the server and sets its two slots
harness/run_main.sh speed               # fixed-work benchmark, about 5 minutes
harness/run_main.sh smoke               # builds the 40 solvers, 10-second runs
harness/run_main.sh select              # seed 1 on the server's public instances, about 17 hours
harness/run_main.sh main                # all remaining runs, about 13.5 days
harness/run_main.sh status              # progress
harness/run_main.sh pack                # one file with the server's results, for the laptop
```

On the laptop, between and after the stages:

```
python3 harness/check_selection.py --apply   # after select: the final-solver rule
python3 harness/merge_main.py                # after main: one table of all runs, with checks
```
