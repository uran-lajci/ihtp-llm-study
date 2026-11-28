# A Coding Agent as Algorithm Designer

Data, code and records of the study *A Coding Agent as Algorithm Designer: An Evaluation on the Integrated Healthcare Timetabling Competition 2024* by Uran Lajçi and Kadri Sylejmani.

A coding agent (Claude Code with Claude Opus 5.5) wrote 40 solvers for the problem of the IHTC-2024 competition in sandboxed sessions without internet access: 30 in one-hour sessions that each focused on one public instance, and 10 in four-hour sessions that built one general solver from the first 30. All 40 solvers were then run on the 30 public and the 30 hidden instances under the rules of the competition final (600 seconds, 4 threads, 10 runs per instance), which gives 24,000 runs.

## Contents

| Folder | Content |
|---|---|
| `sessions/` | The 40 development sessions: prompt, full log and the solver repository of each |
| `solvers/`, `solver_versions/` | The 30 final first-stage solvers, and every committed version |
| `workspace_template/`, `hidden/` | What the agent saw (problem description, validator, public instances), and the hidden instances |
| `results/main/` | Every run of the experiment with its solution file, the merged score table and the analysis output (`summary/`) |
| `results/analysis/`, `analysis/` | The annotations of the solvers and the sessions that made them |
| `probes/`, `workspace_disguised/` | Two tests on why the agent chose its method: a recall test and sessions on the problem with all names changed |
| `baselines/` | Published results of the competition used for comparison |
| `harness/`, `prompts/`, `config/` | Scripts, prompts and fixed settings |

## Documents

- [STUDY.md](STUDY.md): the full definition of the study, the sandbox, the data sources and the record of the development sessions.
- [METHOD.md](METHOD.md): how the solvers were created.
- [EXPERIMENTS.md](EXPERIMENTS.md): the plan of the experiment, the analysis and every deviation from the plan.
- [SETUP.md](SETUP.md): the evaluation servers and the commands that were run on them.

## Reproducing the analysis

The analysis reads the stored runs; no solver has to be run again.

```
python3 harness/merge_main.py      # merges the runs of the six servers and checks them
python3 harness/analyze_main.py    # tests and summary tables, written to results/main/summary/
python3 harness/plot_main.py       # figures
```

Running a solver again needs g++ and the command given in the prompts:

```
g++ -O3 -std=c++20 -pthread -Iinclude solver/*.cpp -o solver/ihtp
./solver/ihtp <instance.json> <solution.json> <time_limit_s> <seed>
```

## Sources

The problem description, the instances, the validator and the published results are those of the organizers of IHTC-2024 (https://ihtc2024.github.io). The table of best known scores is the one of 29 October 2026.

## Licence

The code and the records of this study are released under the MIT licence ([LICENSE](LICENSE)). The files of the competition (problem description, instances, validator and published results) belong to its organizers, and `json.hpp` is the JSON library of Niels Lohmann under its own MIT licence.
