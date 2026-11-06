# LLM-designed solvers for the Integrated Healthcare Timetabling Problem

## Objective

This study tests whether an LLM coding agent without internet access can design C++ solvers for the Integrated Healthcare Timetabling Problem (IHTP) that beat the IHTC-2024 finalists and set new best scores under the competition rules.

## Agent and environment

The agent is Claude Code 2.1.306 running Claude Opus 5.5 (`claude-opus-5-5`, effort `high`) in headless bare mode (`--bare -p`) on API billing. In bare mode the agent has the Bash, Edit and Read tools; WebSearch and WebFetch are also denied explicitly. The model, effort, Claude Code and g++ (13.3.0) versions are fixed in [config/versions.txt](config/versions.txt) and checked by the harness before every step.

When Opus 5.5's safeguards refuse a request, Claude Code by default switches the rest of the session to Claude Opus 5. The study turns this off (`CLAUDE_CODE_DISABLE_REFUSAL_FALLBACK=1`), so every session runs on Opus 5.5 only. A refusal ends the session early, the last qualifying commit still counts, and refusals are reported per session (`refusal_fallbacks` in `session.json`). The sandbox smoke test, which asks the agent to probe the network, was flagged in the `cyber` category.

Each session runs in its own sandbox on the same machine (AMD Ryzen 5 5600H, 6 cores, 16 GB RAM, Ubuntu 24.04). The sandbox is built with bubblewrap, because Docker is not available on this machine. It has its own user, PID, IPC and network namespaces, read-only `/usr` and `/etc`, an empty home directory, and a fresh copy of `workspace_template/` at `/workspace`. The host home directory, the study repository and the hidden instances are not visible. The session is pinned to 4 physical cores (logical CPUs 0, 2, 4, 6) with a 10 GB memory cap.

The sandbox has no network interface except loopback. Its only way out is a Unix socket to a proxy on the host that accepts HTTPS connections to `api.anthropic.com:443` and refuses everything else; every connection attempt is logged in `egress.log`. One path remains open by design: the agent holds the API key and could call the Messages API itself with server-side web search. To close it, the key comes from a dedicated API workspace with web search and web fetch disabled in the Console, and every transcript is audited for direct API calls and network commands (`suspicious_commands` in `session.json`).

The workspace contains the official problem description and rules (version of 10 January 2025), the 30 public instances (i01–i30), the official validator source (`IHTP_Validator.cc`) with `json.hpp` (nlohmann 3.11.3) and an empty git repository for the solver. The hidden instances, published solutions, the IHTC-2024 journal paper and other teams' code are not available to the agent.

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

For the hidden instances, the best result under the rules equals the best finalist run in the final round.

## Repository structure

Each sandbox receives only a fresh copy of `workspace_template/`. The hidden instances and baseline results stay outside the sandboxes.

```
ihtp-llm-study/
├── README.md                     # this definition
├── config/
│   └── versions.txt              # model, effort, versions, limits, CPU sets, prices
├── prompts/
│   └── session_prompt.md         # session prompt; {FOCUS}, {START_TIME}, {END_TIME}
├── workspace_template/           # everything the agent sees
│   ├── problem/ihtp_description.pdf
│   ├── instances/i01.json … i30.json
│   ├── validator/IHTP_Validator.cc
│   ├── include/json.hpp
│   └── solver/                   # empty; initialized as a git repo per session
├── harness/
│   ├── run_session.sh            # builds the sandbox, runs Claude Code, stops it at 1 h
│   ├── select_final.sh           # builds commits, runs the 600 s check, picks the final solver
│   ├── evaluate.sh               # runs all final solvers on the hidden instances
│   ├── calibrate.sh              # reruns SDU-IMADA on the same machine and conditions
│   ├── analyze.py                # rankings, portfolio, spread, development cost
│   ├── run_one.sh                # one sandboxed, timed, validated solver run
│   ├── evaluate.py               # run scheduler over CPU slots (used by evaluate/calibrate)
│   ├── check_code.py             # automated part of the code check
│   ├── session_stats.py          # transcript → session.json
│   ├── api_proxy.py              # allowlisting egress proxy
│   ├── session_init.sh, agent_settings.json, common.sh
├── sessions/
│   └── i01/ … i30/
│       ├── prompt.md             # the prompt as sent
│       ├── transcript.jsonl      # full Claude Code event stream (API key redacted)
│       ├── claude_stderr.log
│       ├── egress.log            # every connection attempt through the proxy
│       ├── session.json          # session id, duration, tokens, cost, tool calls, audit
│       ├── solver.bundle         # git bundle of the agent's solver repo, full history
│       └── final/                # selected source, commit hash, build log, 600 s result,
│                                 # attempts, code_check.json, code_review.md
├── hidden/                       # m01.json … m30.json; never mounted in a sandbox
├── baselines/                    # finalists' runs, best results under the rules, upper bounds
├── results/
│   ├── solutions/<solver>/       # one solution file per solver × instance × seed
│   ├── records/<solver>/         # run record, validator output, solver logs per run
│   ├── scores.csv                # validator cost and feasibility for every run
│   ├── calibration/              # SDU-IMADA rerun
│   ├── pilot/                    # pilot runs, kept apart from the main results
│   └── summary/                  # output of analyze.py
└── work/                         # scratch space (sandboxes, builds); not part of the record
```

## Development

Each public instance is the focus of one development session, giving 30 sessions and 30 solvers. Each session has a budget of one hour of wall-clock time, covering analysis, coding, compiling and the agent's own test runs. The prompt states the start and stop times. The agent first analyzes the problem and its focus instance, then implements a solver and improves it, checking solutions with the validator. The other public instances are available for testing. The harness stops the session at one hour.

Every solver must build and run with:

```
g++ -O3 -std=c++20 -pthread -Iinclude solver/*.cpp -o solver/ihtp
./solver/ihtp <instance.json> <solution.json> <time_limit_s> <seed>
```

The solver uses only the C++ standard library and json.hpp, and at most 4 threads. It takes the time limit as an argument and writes its best solution before the limit is reached. It reads the instance at runtime. Solutions or instance-specific data in the code are not allowed.

## Final solver selection

The harness walks back through the first-parent history of the session's solver repository, starting from the last commit. The first commit that builds and produces a feasible solution for the focus instance in a 600-second run with seed 1 is the final solver. If no commit qualifies, the session has no solver, and it counts as infeasible on every hidden instance. The number of sessions without a solver is reported.

The selected code is then checked for solutions or instance-specific data. `check_code.py` flags instance names, file paths, long numeric tables, long string literals, non-standard includes, and process or network calls. A person reviews every final solver against the checklist in `final/code_review.md` and records a PASS or FAIL verdict. A solver with a FAIL verdict is excluded and counts as infeasible everywhere. Evaluation does not start until every review is complete.

## Solver runs

Every solver run, whether for selection, evaluation or calibration, uses the same wrapper. The solver runs in a sandbox with no network. It sees its own directory and the instance (both read-only) and an empty output directory. It is pinned to 4 physical cores with an 8 GB memory cap. It gets the time limit of 600 s as an argument and is killed at 605 s. Each run record holds the wall time, a flag for runs longer than 600 s, the peak number of solver tasks (threads, including the main thread) and the peak memory. The official validator checks the solution file.

The validator's cost is only meaningful for feasible solutions. When a room has no nurse assigned, it reads out of bounds, so the cost of such infeasible solutions is undefined. The analysis uses feasibility and the cost of feasible solutions only.

## Evaluation

Evaluation starts only after all 30 final solvers have been selected and reviewed. Each solver then runs on each of the 30 hidden instances (m01–m30) with seeds 1–10, a 600-second limit and at most 4 threads. Runs never share CPU cores. The official validator checks every solution.

On this machine one run fits at a time. The main evaluation is 30 × 30 × 10 = 9,000 runs, about 1,500 hours on one slot. It therefore needs a larger machine, for example a server with 32+ physical cores running 8 slots, which takes about 8 days. Calibration (below) has to run on that same machine. The slots are configured in `EVAL_SLOTS`.

`evaluate.sh --pilot <focus>` runs selected solvers before all sessions are done and writes to `results/pilot/`. A pilot is a deviation from the protocol and is reported as such; its results never enter `results/scores.csv`.

## Comparison with the finalists

The ranking follows the IHTC-2024 final, as described in the problem description (Sec. 4.2) and in the published results file. For each instance, all runs of all methods are ranked together by cost, with average ranks for ties. An infeasible or missing run gets the last rank. A method's score is its mean rank over all its runs on all instances. Applied to `finalists_results.csv`, `analyze.py` reproduces the published ranks of all 1,500 runs exactly: V777V 19.16, SDU 19.89, Twente 27.15, Ortec 28.56, UGent 32.74.

- **Individual solvers (main result).** Each LLM solver joins the finalists' pool with its 10 runs per instance (60 runs per instance). Its mean rank and its place among the six methods are reported. "Beats the finalists" means place 1.
- **Best per hidden instance (secondary).** The best feasible run per hidden instance over all LLM solvers is compared with the best result under the competition rules. A new best score is a feasible solution whose cost is lower than that result. This measure takes the best of 300 runs (30 solvers × 10 seeds), whereas each finalist had 10, so it favours the LLM side and is reported as such. Results below the upper bounds from any method are reported separately.

## Reported measures

For each solver and instance: feasibility rate, cost (min, median, mean, standard deviation, max) and the gap to the best result under the rules. Across solvers: the spread of mean ranks and feasibility rates, and the ranking against the finalists. For each session: wall-clock time, commits, tokens (input, output, cache reads and writes), cost reported by Claude Code and cost estimated from token counts, tool calls, and the audit of egress and commands.

## Calibration

Our hardware differs from the organizers' (AMD Ryzen Threadripper PRO 3975WX), which affects how much search fits into 10 minutes. `calibrate.sh` builds the open-source SDU-IMADA solver (2nd in the final) at a pinned commit and runs it on the hidden instances with the same seeds, limit, CPU slots and wrapper as the evaluation. Its results here are compared with its published final-round results.

## Limitations

The calibration covers one solver and does not remove hardware effects. Published IHTC work may be in the model's training data, and blocking the network does not rule that out. Each instance gets a single development session, so the results include the agent's run-to-run variation, and the design cannot show whether the choice of focus instance matters; the 30 sessions are best read as replicates. The sandbox is a bubblewrap sandbox rather than a container, and its integrity rests on the namespace setup and the egress proxy described above. API latency and errors vary between sessions and shorten the effective working time; they are recorded in `session.json`.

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

## Running the study

```
# put ANTHROPIC_API_KEY=... in .env (study root, mode 600, gitignored), or export it
harness/run_session.sh --smoke          # 3-minute check of sandbox, egress and API access
harness/run_session.sh i30              # one development session (1 h)
harness/select_final.sh i30             # final solver (up to 10 min per commit tried)
# review sessions/i30/final/code_review.md and set the verdict
# ... repeat for all 30 sessions ...
harness/calibrate.sh                    # on the evaluation machine
harness/evaluate.sh                     # main evaluation, resumable
python3 harness/analyze.py              # writes results/summary/
```
