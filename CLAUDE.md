# Guide for Claude Code in this repository

## What this repository is

A study of a coding agent (Claude Code with Claude Opus 5.5) as an algorithm designer, using the Integrated Healthcare Timetabling Problem of the IHTC-2024 competition as the test bed. The agent wrote 40 solvers in sandboxed sessions: 30 specialists (one hour, one focus instance each) and 10 generalists (four hours, built from the 30 specialists). The study measures them; it does not improve them.

The paper is a computational study by Uran Lajçi and Kadri Sylejmani. It is written first as a pre-print that stands on its own; Operations Research Forum remains the target journal.

## Where things are

| File or folder | Content |
|---|---|
| [EXPERIMENTS.md](EXPERIMENTS.md) | The current plan: one experiment, 40 solvers × 60 instances × 10 seeds. This is the authority on what is run and how it is analysed |
| [SETUP.md](SETUP.md) | The six evaluation servers and the commands to run on them |
| [PAPER_STRUCTURE.md](PAPER_STRUCTURE.md) | The authority on the paper: authors, narrative, research questions, sections, figures, limitations, the texts of the declarations and the open decisions |
| [README.md](README.md) | The study definition, the sandbox, the data sources and the deviations during the sessions |
| [METHOD.md](METHOD.md) | How the 40 solvers were created: the prompts, the sessions and what the agent did in them |
| `config/` | Fixed settings (`versions.txt`), the 40 solvers (`solvers.csv`, `solvers_final.csv`), the instance-to-server table (`assignment.csv`) |
| `harness/` | Scripts. For the experiment: `server_setup.sh`, `run_main.sh`, `build_main.sh`, `evaluate.py`, `run_one.sh`, `check_selection.py`, `merge_main.py` |
| `sessions/` | Records of the 40 development sessions (prompt, transcript, solver repository as a git bundle) |
| `solver_versions/`, `solvers/` | Every committed specialist version, and the 30 final specialists |
| `workspace_template/instances/`, `hidden/` | The 30 public and the 30 hidden instances |
| `baselines/` | Published results: the finalists' runs and the best known scores |
| `results/main/` | Results of the experiment, one folder per server; `summary/` holds the analysis output and the figures |
| `manuscript/` | The paper, in the Springer Nature template (`sn-jnl.cls`): `main.tex`, one file per section in `sec/`, `references.bib`, the explanatory figures and the toy instance in `figures/` (`preview.tex` shows all figures), and `make_tables.py`, which writes the appendix tables to `generated/` from the result files. Build with `latexmk -pdf -outdir=build main.tex` inside `manuscript/`. Red `[...]` items in the PDF are open. Not in git |
| `paper/` | The first draft of 26 November 2026 (`main.tex`, `main.pdf`), which follows the old outline. Its facts, numbers and tests are the source for the new text; its wording and figures are not kept. Also `make_tables.py`, which writes the appendix tables from the result files. Not in git |
| `papers/` | PDFs: the two style references (the Multilingual Sentiment Analysis paper and the Hash Code pre-print) and the literature for Related Work. Not in git |
| `results/e3/`, `results/e4/`, `results/summary/` | Runs on the earlier server. Not results of the paper |
| `work/` | Scratch space, not in git |

## Rules

**Runs**

- Never start, schedule or chain a session, a stage or an evaluation on your own. Prepare the command and tell the user; the user starts every run, on the servers and on the laptop. Short tests of harness code (a few seconds per run, output under `work/` or the scratchpad) are fine, and you say that you ran them.
- The servers are operated by the user by hand. You have no access to them. When something must happen on a server, give the exact command.
- The hidden instances are used only in the `main` stage. Do not run anything on them before `config/solvers_final.csv` exists, and do not use them in any test.
- Do not generate new solvers or new development sessions. Do not edit any solver source: a solver that fails to build or is infeasible is a result.
- Do not run other teams' solvers. Comparisons use published results only. This is a decision of the study, not a limitation, and is not to be raised.

**The record**

- Do not use numbers from `results/e3/`, `results/e4/` or `results/summary/` as findings. They may be mentioned only as history, and for the score table that the generalist sessions received.
- Nothing in `sessions/`, `solver_versions/`, `solvers/`, `baselines/`, `hidden/` or `workspace_template/` is changed.
- A change to `config/versions.txt`, to the assignment or to the analysis after the `select` stage has started is a deviation: record it in EXPERIMENTS.md with the date and the reason.
- The entries on interrupted sessions in README.md and `sessions/_aborted/` stay as they are.
- Report outcomes as they are, including failed and infeasible runs.

**The paper**

- Follow PAPER_STRUCTURE.md: Abstract, Introduction, Related Work, Methodology, Experimental Setting, Results and Analysis, Limitations, Conclusion and Future Work.
- The paper is self-contained and has a narrative. It explains the problem in words and with a toy instance, and it has a Related Work section on solvers for the IHTP and on LLMs for combinatorial optimization. It has no mathematical model of the problem.
- Related Work is written from the PDFs in `papers/`. Cite only work that was read.
- Figures are simple: one message each, no clutter.
- Authors: Uran Lajçi (with ç; Faculty of Electrical and Computer Engineering, University of Prishtina, and Care Software) and Kadri Sylejmani (Faculty of Electrical and Computer Engineering, University of Prishtina, and Center for Artificial Intelligence, University of Prishtina).
- The codings of the solvers and the review of the 40 sources were made by Claude Code and not checked by a person. The paper says that Claude Code made them. It does not mention the check by a person that was planned and not made, nor that no person checked them; that fact is recorded in EXPERIMENTS.md only. Do not propose a human check again.
- No Acknowledgements section. The funding statement names the Center for Artificial Intelligence for the credits to run the language models and thanks the Faculty of Electrical and Computer Engineering of the University of Prishtina for the servers. No DOI for the repository.
- No publication fee: the subscription route of the journal.
- Best known scores "by others" are the snapshot `baselines/upper_bounds_20261029.csv`. The organisers' live table contains solutions from this study since 2 November 2026. The paper is written as if those 17 solutions had not been sent: it cites the table with its date, does not mention the submission, and reports new best solutions from the main experiment only.

**Git**

- Commit and push only when the user asks.
- The servers pull from GitHub between stages, so anything they need must be committed and pushed first.

## Writing

Documents in this repository are written in plain, direct English: short sentences, British spelling, dates written out with the year, numbers with their units, and no claims beyond what was measured.

The paper is written differently. Its language is at the level of the two style references in `papers/`: "we", full sentences that are linked to each other, a short opening for each section, simple words, and the spelling of the Hash Code pre-print (optimization, organized, analysing). It tells the story set out in PAPER_STRUCTURE.md and is not a list of what was done. The rule on claims holds for the paper too: nothing beyond what was measured, and each limit next to its result.

## Testing harness changes

The laptop has g++ 13.3 and one evaluation slot. To try a stage there with short runs, copy `harness/`, `config/`, `workspace_template/`, `hidden/`, `solver_versions/` and a few `sessions/gNN/solver.bundle` files to a scratch folder, set a short `TIME_LIMIT` and two seeds in that copy's `config/versions.txt`, cut `config/solvers.csv` and `config/assignment.csv` down to a few rows, and run with `IHTP_SERVER=LYDRA IHTP_ALLOW_GXX=1`. Never shorten the limits in the real `config/versions.txt`.
