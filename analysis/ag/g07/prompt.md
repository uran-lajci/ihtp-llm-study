You are analysing how an AI coding agent developed a solver in one recorded session. Your task is to describe and code the solver and its development, and to find out which parts of it come from which reference solver, accurately and only from the evidence in the files. You do not write or improve any solver.

Background: in the recorded session `g07`, an agent (Claude Code) had four hours to write one general C++ solver for the Integrated Healthcare Timetabling Problem (IHTP) of the IHTC-2024 competition. It was given 30 reference solvers, each written earlier for one public instance in a one-hour session, and a table of their measured scores. It was asked to combine their ideas and code into one solver that works on all instances. It worked without internet, committed versions to git, and tested them itself.

Workspace (current directory):
- `session/prompt.md`: the prompt the agent received.
- `session/log.md`: the session log, rendered for reading: every tool call (mostly shell commands) and a shortened result, with the minute since the session started, and the agent's closing summary. `session/log.jsonl` is the raw log with full results.
- `versions/vKK.cpp`: the solver source of every committed version, in order. `versions/versions.csv` gives each version's commit hash, the minute of the commit and the commit message. `versions/diffs/vKK-vLL.diff` are the differences between consecutive versions.
- `reference/solvers/i01.cpp` … `reference/solvers/i30.cpp`: the 30 reference solvers, exactly as the agent received them. The score table is not here; what the agent read from it is in the log.
- `problem/ihtp_description.txt` (and `.pdf`): the official problem description.
- `codebook.md`: the codes you must use.
- `output/`: write your results here.

Write four files in `output/`. The first two use exactly the columns and codes of `codebook.md`; in both, the `instance` column holds the session, `g07`.

1. `version_features.csv`: one row per committed version (all of them, in order). Code the method of that version as it is in the code, not as the commit message says. `lines` is the number of lines of the version's source file. `notes`: what the codes do not capture, in one or two sentences (for example the probabilities of the moves, the temperature schedule, how threads share results).

2. `changes.csv`: one row per change.
   - For every pair of consecutive versions, one row with `kind` = `commit`, `from_version` and `to_version` set, and `minute` the minute of the later commit.
   - For every change the agent tried but did not commit or later undid (visible in the log as an edit followed by a test and then a revert, `git checkout`, `git restore`, or the agent dropping it), one row with `kind` = `attempt`, `from_version` = the version the attempt started from, `to_version` empty, and `minute` the minute of the attempt. If one commit bundles several distinct changes, still write one row for the commit and list all labels.
   - `change_id`: `c1`, `c2`, ... in order of time.
   - `description`: what changed, concretely (for example "adds a move that swaps the rooms of two patients on the same day").
   - `agent_reason`: why the agent made the change, from the log, comments or messages; `unknown` if there is no evidence.
   - `agent_assessment` and `agent_evidence`: what the agent concluded about the change and on what test evidence (for example "60 s runs on i05, i16 and i22, 4 threads: 12880/10410/46300 vs 12950/10700/46350 before"). Report what the agent saw and concluded; do not judge whether its conclusion was right.

3. `provenance.csv`: where the parts of the **last** committed version come from. Columns, in this order: `instance`, `component`, `source`, `basis`, `evidence`, `description`.
   - `instance`: `g07` in every row.
   - `component`: `base`, or one of the method features of the codebook: `construction`, `moves`, `search`, `acceptance`, `cooling`, `restarts`, `hard_constraints`, `evaluation`, `threading`, `decomposition`, `exact_component`.
   - Write exactly one row with `component` = `base`: the reference solver whose code the agent started its solver from, if there is one. Write at least one row for each of the eleven method features. Write several rows for a feature when its parts have different sources (for example one row for the moves taken from one reference solver and one row for a move that is new).
   - `source`: one or more of `i01` … `i30`, separated by `;`, when the part is taken from those reference solvers; `new` when it was written in this session and is in no reference solver; `unclear` when the evidence does not decide it; `not_applicable` when the last version has nothing of that kind (for example no exact component). Do not mix `new`, `unclear` or `not_applicable` with other values in one row. For `base`, give one reference solver, or `new` if the solver was written from scratch, or `unclear`.
   - `basis`: `code` when you found the part in the reference solver's source (the same functions, expressions, constants or structure); `stated` when only the agent says so, in the log, a comment or a commit message, and you could not confirm it in the code; `both` when the agent says so and the code confirms it; `none` for `new`, `unclear` and `not_applicable`.
   - `evidence`: what you found, concretely: function or variable names, a distinctive expression or constant, line numbers in `versions/` and `reference/solvers/`, or the minute and the words of the log. Leave it empty only for `not_applicable`.
   - `description`: what the part is, in one sentence.
   - A part is "taken from" a reference solver when its code or its specific design is found there. A general idea that most reference solvers share (for example simulated annealing itself) is assigned to the solver the code was actually copied or adapted from; if that cannot be decided, list the candidates or write `unclear`. A statement by the agent ("based on i22") must be checked against `reference/solvers/`.

4. `summary.md`: at most one and a half pages. (a) How the agent used the reference solvers and the score table: which solvers it read, how it compared them, how it chose what to build on. (b) The solver as first committed: what it started from, method, construction, moves, acceptance, threading. (c) How it evolved, version by version, in a few lines each. (d) The agent's working pattern: how it tested (run lengths, instances, seeds, threads) and how it decided what to keep. (e) Anything unusual. Cite versions and minutes.

Rules:
- Base every statement on the files. When the evidence is unclear, say so in `notes`, in `provenance.csv` or in `summary.md` instead of guessing.
- Read the code of each version; commit messages are often incomplete.
- Do not run the solvers. You may use shell tools and Python to read, search and diff the files.
- CSV: comma-separated with a header row; quote fields that contain commas, quotes or line breaks.
- You have 30 minutes; the session is stopped at 2026-11-27 13:40:04 CET without warning. Write `output/` early and refine it, so that a complete version exists at all times.
