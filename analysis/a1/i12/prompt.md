You are analysing how an AI coding agent developed a solver in one recorded session. Your task is to describe and code the solver and its development, accurately and only from the evidence in the files. You do not write or improve any solver.

Background: in the recorded session, an agent (Claude Code) had one hour to write a C++ solver for the Integrated Healthcare Timetabling Problem (IHTP) of the IHTC-2024 competition, focused on public instance `i12`. It worked without internet, committed versions to git, and tested them itself.

Workspace (current directory):
- `session/prompt.md`: the prompt the agent received.
- `session/log.md`: the session log, rendered for reading: every tool call (mostly shell commands) and a shortened result, with the minute since the session started, and the agent's closing summary. `session/log.jsonl` is the raw log with full results.
- `versions/vKK.cpp`: every committed version, in order. `versions/versions.csv` gives each version's commit hash, the minute of the commit and the commit message. `versions/diffs/vKK-vLL.diff` are the differences between consecutive versions.
- `problem/ihtp_description.txt` (and `.pdf`): the official problem description.
- `codebook.md`: the codes you must use.
- `output/`: write your results here.

Write three files in `output/`, using exactly the columns and codes of `codebook.md`:

1. `version_features.csv`: one row per committed version (all of them, in order). Code the method of that version as it is in the code, not as the commit message says. `lines` is the number of lines of the version's source file. `notes`: what the codes do not capture, in one or two sentences (for example the probabilities of the moves, the temperature schedule, how threads share results).

2. `changes.csv`: one row per change.
   - For every pair of consecutive versions, one row with `kind` = `commit`, `from_version` and `to_version` set, and `minute` the minute of the later commit.
   - For every change the agent tried but did not commit or later undid (visible in the log as an edit followed by a test and then a revert, `git checkout`, `git restore`, or the agent dropping it), one row with `kind` = `attempt`, `from_version` = the version the attempt started from, `to_version` empty, and `minute` the minute of the attempt. If one commit bundles several distinct changes, still write one row for the commit and list all labels.
   - `change_id`: `c1`, `c2`, ... in order of time.
   - `description`: what changed, concretely (for example "adds a move that swaps the rooms of two patients on the same day").
   - `agent_reason`: why the agent made the change, from the log, comments or messages; `unknown` if there is no evidence.
   - `agent_assessment` and `agent_evidence`: what the agent concluded about the change and on what test evidence (for example "20 s runs on i01, 4 threads: 3918/3907/3942/3895 vs 4078/4103/4059/4029 before"). Report what the agent saw and concluded; do not judge whether its conclusion was right.

3. `summary.md`: at most one page. (a) The solver as first written: method, construction, moves, acceptance, threading. (b) How it evolved, version by version, in a few lines each. (c) The agent's working pattern: how it analysed the problem, how it tested (run lengths, instances, seeds, threads), how it decided what to keep. (d) Anything unusual. Cite versions and minutes.

Rules:
- Base every statement on the files. When the evidence is unclear, say so in `notes` or `summary.md` instead of guessing.
- Read the code of each version; commit messages are often incomplete.
- Do not run the solvers. You may use shell tools and Python to read, search and diff the files.
- CSV: comma-separated with a header row; quote fields that contain commas, quotes or line breaks.
- You have 30 minutes; the session is stopped at 2026-10-24 17:23:34 CEST without warning. Write `output/` early and refine it, so that a complete version exists at all times.
