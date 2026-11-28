# Paper structure

Version of 26 November 2026. It replaces the outline of 10 November 2026. The experiment behind the paper is in [EXPERIMENTS.md](EXPERIMENTS.md).

## What kind of paper

- **Type.** A computational study. The subject is a coding agent as an algorithm designer. The Integrated Healthcare Timetabling Problem (IHTP) is the test bed, not the subject.
- **First a pre-print.** The paper is written as a pre-print that stands on its own: a reader who knows neither the problem nor the earlier work can follow it.
- **Template.** The Springer Nature template in `manuscript/` (`sn-jnl.cls`, numbered references). The paper is `manuscript/main.tex`, with one file per section in `manuscript/sec/` and the references in `manuscript/references.bib`. Red `[...]` items in the PDF are open.
- **Journal.** Operations Research Forum (Springer) remains the target. It is a hybrid journal: publish through the subscription route, which has no fee, and do not choose open access. Confirm this on the journal's "How to publish with us" page before submitting.
- **First draft.** `paper/main.tex` of 26 November 2026 follows the old outline. Its facts, numbers and tests are correct and are the source for the new text. Its wording and its figures are not kept.

**Title:** *A Coding Agent as Algorithm Designer: An Evaluation on the Integrated Healthcare Timetabling Competition 2024.* Set on 27 November 2026; running title *A Coding Agent as Algorithm Designer*. The abstract was taken out on the same day and is to be written again; the earlier text is kept as a comment in `manuscript/main.tex`.

## Authors

| Author | Affiliations |
|---|---|
| Uran Lajçi (corresponding author) | 1, 2 |
| Kadri Sylejmani | 1, 3 |

1. Faculty of Electrical and Computer Engineering, University of Prishtina, Prishtinë, Kosovë
2. Care Software, Prishtinë, Kosovë
3. Center for Artificial Intelligence, University of Prishtina, Prishtinë, Kosovë

## Language and style

- The level of language is that of the two reference papers in `papers/`: *Multilingual Sentiment Analysis with System One Decision Models and LLM-Guided Question Tuning* and *Zero-Shot Solvers from Large Language Models: An Evaluation on Seventeen Google Hash Code Rounds*.
- The text is written with "we", in full sentences that are linked to each other. Each section opens with one or two sentences that say what it covers. A result is stated, then explained, then set against the next one.
- The text is simple. A term is explained when it first appears. No sentence needs the repository to be understood.
- Spelling follows the Hash Code pre-print: optimization, organized, analysing.
- The paper has a narrative (next section). It is not a list of what was done.
- No claim goes beyond what was measured. Every limit of a result is stated next to the result.

## The narrative

The question of the paper: what happens when a coding agent is given the problem of a competition, an empty repository and one hour?

1. **One hour.** In every one of 30 sessions the agent wrote the same kind of solver, a simulated annealing in four threads, and had a complete version after about three minutes. Of these 30 specialists, 11 would place first among the five IHTC-2024 finalists on the hidden instances.
2. **Does the focus instance matter?** A little. A specialist has a mean rank of 10.2 of 30 on its own instance, against 15.5 by chance. Which session wrote the solver matters more than the instance it was built on.
3. **A second stage.** Given its own 30 solvers, their measured scores and four hours, the agent built ten generalists. All ten place first among the finalists, none has an infeasible run, and their median gap to the best known scores on the hidden instances is −0.52%.
4. **Is it luck?** Ten sessions with the same prompt differ about as much as ten seeds of one solver. The ranking of the 40 solvers on the hidden instances is almost the same as on the public ones (Spearman 0.989).
5. **What the study cannot say.** All ten generalists were built on one strong specialist (i22) and took little from the other 29. There are no control sessions, so the gain of the second stage cannot be assigned to the longer time, to the input or to the goal.

## Research questions

The paper has four research questions. They group the six questions of EXPERIMENTS.md. The measures and the tests are those of the plan; only the presentation changes.

| | Question | Plan |
|---|---|---|
| RQ1 | What does a coding agent build for the IHTP when the prompt names no method, and how does its method relate to those of the competition entries and of the published work on the problem? | Q1 |
| RQ2 | Does developing a solver on one instance specialise it to that instance? | Q2 |
| RQ3 | Does a second stage, in which the agent builds one solver from the 30 specialists, give better solvers, and how much do repeated sessions differ? | Q3, Q4 |
| RQ4 | How do the solvers perform on instances the agent never saw, and how do they compare with the IHTC-2024 finalists and the best known scores? | Q5, Q6 |

## Sections

| # | Section | Content | Source |
|---|---|---|---|
| | Abstract | Written last | |
| 1 | Introduction | Coding agents and the open question; the IHTP in plain words with the toy instance (Figure 1); why this competition is a good test bed; what is missing in earlier work; what we do; the four research questions; the contributions; the organisation of the paper | |
| 2 | Related Work | | `papers/` |
| 2.1 | Solvers for the IHTP | The competition, the methods of the finalists and of the other published approaches, and what they have in common | the IHTP papers in `papers/` |
| 2.2 | LLMs for combinatorial optimization | Evaluation of LLMs as programmers; LLMs that evolve heuristics inside a search (FunSearch, Evolution of Heuristics, ReEvo, AlphaEvolve); agents on score-based problems (ALE-Bench); our own earlier work; where this study stands | the LLM papers in `papers/` |
| 3 | Methodology | Overview of the two stages, in words | |
| 3.1 | Agent and sandbox | What the agent could do, what the workspace held and what it did not | README.md, METHOD.md §1 |
| 3.2 | Specialist sessions | 30 sessions of one hour, one focus instance each; the prompt (Figure 2); the rule for the final solver | METHOD.md §1–3 |
| 3.3 | Generalist sessions | 10 sessions of four hours with one prompt; the 30 specialists and the score table as input | METHOD.md §4, `prompts/general_prompt.md` |
| 3.4 | Measures and statistical tests (renamed from "Analysis" on 27 November 2026, to keep it apart from Section 5) | One paragraph on the measures (median cost, gap, rank, competition rank), then the tests for each research question | EXPERIMENTS.md, "Measures" and "Analysis" |
| 4 | Experimental Setting | | |
| 4.1 | Problem and instances | The 30 public and the 30 hidden instances and their sizes | `workspace_template/instances/`, `hidden/` |
| 4.2 | Agent and model | Claude Code version, model, effort, tools, the development machine | METHOD.md §1 |
| 4.3 | Evaluation runs | 40 solvers × 60 instances × 10 seeds under the competition rules; that the final solver of a session is its last commit, and the review of the 40 sources by Claude Code, in one short paragraph; six servers, one instance per server, same code and order, as running text. The speed check and the appendix on the servers were removed on 28 November 2026 by decision of the authors; the Limitations keep one sentence on the slowdown of two runs side by side. By decision of the authors on 28 November 2026, the paper does not mention the rule for disturbed runs or the 26 runs that were repeated under it; both stay recorded in EXPERIMENTS.md and in the result files | EXPERIMENTS.md, SETUP.md |
| 4.4 | Reference results | The published runs of the five finalists and the machine they were made on; the best known scores of 29 October 2026 | `baselines/`, competition paper |
| 5 | Results and Analysis | | |
| 5.1 | The sessions | Length, commits, tool calls and cost; how the agent worked; the first commit after about three minutes | `sessions/*/session.json`, METHOD.md §2 and §4 |
| 5.2 | What the agent builds (RQ1) | The common design of the 30 specialists; what varies; how a solver changes from the first to the last commit; what the generalists took from the specialists, from their codings | `analysis/a2/`, `results/analysis/` |
| 5.3 | Specialisation (RQ2) | Own specialist against the other 29 on each public instance; permutation test | `results/main/summary/` |
| 5.4 | The second stage (RQ3) | Generalists against specialists on both instance sets; each generalist against the specialist of each instance; the role of the i22 specialist; the spread of the ten sessions against the spread between seeds; the length of the generalists against their rank (descriptive, added 27 November 2026) | `results/main/summary/` |
| 5.5 | Unseen instances and the state of the art (RQ4) | Public against hidden mean rank; feasibility; each solver as a sixth entrant among the finalists; gap to the best known scores; runs that improve on the best known scores as a secondary result | `results/main/summary/`, `baselines/` |
| 6 | Limitations | See below | |
| 7 | Conclusion and Future Work | What the study shows about the agent, what it does not show, what a practitioner can take from it, and what should be studied next | |
| | Declarations | Texts below | |
| | Appendices | A the full prompt of the generalist sessions (added 27 November 2026); B all 40 solvers; C the heat map; D the runs that improve on the best known scores | `sessions/g01/prompt.md`, `manuscript/make_tables.py` |

The evaluation runs themselves (dates, feasible runs, disturbed runs) are reported in one paragraph at the start of Section 5.

## Figures and tables

Figures are simple: one message each, few colours, no legend that needs study. Explanatory figures are drawn in TikZ so that their fonts match the text.

| | Content | Section |
|---|---|---|
| Figure 1 | A toy instance of the IHTP and one solution: six patients, two rooms, one operating theatre, five days, with the nurse of each room in each shift. The solution is checked with the official validator (no violation, cost 525). Files: `manuscript/figures/fig_toy.tex` and `fig_toy_patients.tex`, written by `make_toy.py` | 1 |
| (removed) | The overview figure of the method was taken out on 27 November 2026 by decision of the authors; the first paragraph of Section 3 gives the overview in words. The file `manuscript/figures/fig_method.tex` is kept but not used. The figures after it were renumbered | 3 |
| Figure 2 | The specialist prompt in a box. To write with the text | 3.2 |
| (removed) | The figure with one line per specialist session and one dot per commit (`fig_commit_times`) was taken out on 28 November 2026 by decision of the authors, in favour of the two figures below. The script still draws it | 5.1 |
| Figure 3 | Mean time of the first to the tenth commit over the specialist sessions, with the earliest and latest time and the number of sessions that have such a commit (`fig_commit_mean`). Added 28 November 2026 | 5.1 |
| Figure 4 | Number of commits of each of the 30 specialist sessions, as bars (`fig_commit_counts`). Added 28 November 2026 | 5.1 |
| Figure 5 | Rank of each specialist on its own focus instance, as one bar per specialist with the value above it, the chance level of 15.5 as a dashed line and the observed mean of 10.2 as a solid line (`fig_own_rank_bars`). On 28 November 2026 this replaced the dot plot of the same data (`fig_own_rank`), which the script still draws | 5.3 |
| Figure 6 | Mean rank of each of the 40 solvers on the public against the hidden instances (`fig_public_hidden`) | 5.5 |
| Figure 7 | The headline: mean gap to the best known score on the hidden instances, one mark per solver, with the five finalists from their published runs (`fig_hidden_gap`) | 5.5 |
| Figure 8 | Place of each solver among six when it joins the five finalists alone (`fig_places`). Used in the text in place of Table 6; the competition ranks are given in the sentences around it | 5.5 |
| Figure A1 | The full prompt of a generalist session, in a box | Appendix A |
| Figure C2 | Heat map, 30 specialists × 30 public instances (`fig_specialists_heatmap`), set on a landscape page | Appendix C |
| Table 1 | The two kinds of session: number, time limit, input, goal, final-solver rule, dates | 3 |
| Table 2 | The two instance sets in numbers | 4.1 |
| Table 3 | The sessions in numbers: length, commits, tool calls, lines, cost | 5.1 |
| Table 4 | Design of the 30 specialists: what all share, what varies, how many | 5.2 |
| Algorithm 1 | The design shared by the ten generalists, as pseudo-code: the i22 specialist (annealing in four threads that share the best solution) and the final descent that all ten sessions added. Written from the source files on 27 November 2026; the text below it gives what differs between the generalists | 5.2 |
| Table 5 | Generalists and specialists on the two instance sets | 5.4 |
| Table 6 | Hidden instances: competition rank and place among the six. Not in the text; replaced by Figure 8 | |
| Table 7 | Runs that improve on the best known scores, per instance | Appendix D |

The numbers in the text follow the figures and tables as compiled, so the numbering in the PDF differs slightly from this list (the place figure is Fig. 7 and the gap figure Fig. 8). The appendix tables are written by `manuscript/make_tables.py` from the result files. The result figures are written by `harness/plot_main.py` to `results/main/summary/` as SVG, PNG and PDF. Except for the heat map they are drawn at their printed size (text width 372 points, text of 8 to 9 points). Generalists are blue circles and specialists orange diamonds in every figure; the finalists are grey squares. `manuscript/figures/preview.tex` shows all figures at the text width of the paper with draft captions, and `figcolors.tex` holds the colours for the preamble. The finalists' gaps in Figure 7 of this list (Fig. 8 in the PDF) are a descriptive addition to the planned analysis (EXPERIMENTS.md, "Deviations").

## What the paper still does not contain

- No mathematical model of the problem. The constraints and the cost terms are explained in words and with Figure 1; the formal definition stays with the IHTC-2024 specification.
- No runs of other teams' solvers. Related Work describes their methods; the comparison uses their published results only.
- No numbers from the runs on the earlier server, except as the score table that the generalist sessions received. Section 3.3 says in one sentence how closely that table agrees with the evaluation runs (added 27 November 2026).
- No claim of a new method for the IHTP.

## Limitations

- **No control for the second stage.** A generalist had four hours instead of one, the 30 specialists and their scores as input, and a different goal. The study cannot separate these.
- **Training data.** The model may have seen published work and code on this problem. The network was blocked, but that does not rule it out. The claim is about what the agent produces in this setting, not about whether it invented the method.
- **One agent, one model, one prompt per kind of session.** The results hold for Claude Code with Claude Opus 5.5 and these prompts. The specialist sessions were run once per instance; only the generalist sessions were repeated.
- **The score table of the generalists.** The generalists were given measured scores on the public instances, so the public instances are not an independent test of them. The hidden instances are.
- **Codings and code review by a language model.** The codings behind RQ1 were made by Claude Code and the review of the 40 sources by Claude Code with a later model. Five of the 30 codings were repeated and agree well, but agreement between sessions of one model is not the same as correctness.
- **Different machines.** The finalists' runs were made on the organisers' machine, which Rule 7 of the competition names as an AMD Ryzen Threadripper PRO 3975WX at 3.50 GHz with 64 GB of memory under Ubuntu 22.04 (competition paper, Appendix C; `papers/The Integrated Healthcare Timetabling Competition 2024.pdf`). Our runs were made on six servers with an Intel Xeon Bronze 3106 at 1.70 GHz. The limits (600 seconds, four threads, ten runs) are the same. No common speed measurement of the two machines exists. By clock rate our servers are the slower ones, so the difference is unlikely to favour our solvers, but the paper states this as a limit and not as a result.
- **Shared servers.** Other load was measured, runs above a fixed limit were redone, and two runs side by side slowed each other by at most 3.8%.
- **One method.** The agent wrote simulated annealing in every session. The study says nothing about problems on which that is a poor choice.

## Declarations

There is no Acknowledgements section: by decision of the authors on 28 November 2026 the thanks are part of the funding statement. Each declaration has its own run-in heading (`\bmhead`).

**Funding.** We thank the Center for Artificial Intelligence of the University of Prishtina, which provided the credits for running the language models, and the Faculty of Electrical and Computer Engineering of the same university, which provided the servers on which the experiments were run.

**Competing interests.** The authors have no competing interests to declare.

**Data and code availability.** The repository of the study holds the prompts, the full logs of the 40 development sessions, every committed version of every solver, the harness, the record and the solution file of each of the 24,000 runs, the analysis scripts and their output: https://github.com/uran-lajci/ihtp-llm-study. The competition files are available from the organisers. No archived copy with a DOI is made.

**Use of AI tools.** Wording of 28 November 2026, shortened by the authors; Uran checks it against the journal's policy at the end. It no longer says that the solvers were written by Claude Code (that is the study itself), that Claude Fable 5.2 was also used for the harness, the analysis scripts and the figures, or that no AI tool is an author.

> The codings of the solvers (Section 3.4) and the review of their source code (Section 4.3) were made by Claude Code. Claude Code with the model Claude Fable 5.2 was used to draft and edit the text of this article. The authors directed this work, reviewed the article and take full responsibility for its content.

## Decisions

Settled on 26 November 2026:

- Two authors, with the affiliations above.
- The paper has a Related Work section and explains the problem with a toy instance. This reverses the outline of 10 November 2026.
- The codings of the 30 specialists are not checked by a person. The paper says that they were made by Claude Code. Decided on 27 November 2026: the paper does not mention the check by a person that was planned and not made, nor that no person checked the codings or the code review. That fact stays recorded as a deviation in EXPERIMENTS.md.
- No DOI for the repository.
- The funding text above.
- The paper is written as if the 17 solutions of October 2026 had not been sent to the organisers. It does not mention the submission or the acceptance. The best known scores are the organisers' table of 29 October 2026, cited with that date. New best solutions are reported from the main experiment only, as one result among the others. All 17 instances are among the 22 public instances on which a run of the main experiment is below that table; on 15 of them the main experiment's best run is also below the accepted solution, and on i17 and i19 it is slightly above it (39,830 against 39,730 and 42,993 against 42,883).
- The 10 generalists are coded with the codebook of the specialists, in ten analysis sessions that the experimenter starts. They were run on 27 November 2026, and Section 5.2 is written from them (`results/analysis/generalist_*.csv`). Each generalist was coded once, and the paper says so.
- Neither author has a competing interest.
- The repository will be public when the pre-print is posted.

Still open:

1. Settled on 26 November 2026: the organisers' later method (Zanazzo et al.) is described in Related Work and set next to the generalists in one cautious sentence in Section 5.5, with its published mean rank among the finalists (21.6, against 24.3 for the winner). Recorded in EXPERIMENTS.md.
2. Length limit and required declarations of the journal: to read in its submission guidelines before submitting.
3. The AI-tools statement: to check against the journal's policy at the end.

## Order of writing

1. The figures. Done on 26 November 2026, except the prompt figure (now Figure 2) and the redrawing of the heat map.
2. Sections 3 and 4, from the first draft and METHOD.md. Written on 26 November 2026 (`manuscript/sec/methodology.tex`, `manuscript/sec/setting.tex`); the item on the codings of the generalists in Section 3.6 was written on 27 November 2026.
3. Section 5, one research question at a time. Written on 26 November 2026 (`manuscript/sec/results.tex`); the account of what the generalists took from the specialists in Section 5.2 was written on 27 November 2026, from the ten codings.
4. Section 2, from the PDFs in `papers/`. Only work that was read is cited. Written on 26 November 2026 (`manuscript/sec/related.tex`, references in `manuscript/references.bib`). Section 5.2 now also sets the agent's method against the finalists' methods.
5. Sections 1, 6 and 7. Written on 26 November 2026 (`manuscript/sec/introduction.tex`, `limitations.tex`, `conclusion.tex`).
6. Abstract last. Written on 26 November 2026, in `manuscript/main.tex`.

No red item is open in the text. The codings of the generalists changed five more places: the answer to RQ1, the paragraph on the i22 specialist and the answer to RQ3 in Section 5, the summary of the answers in the Introduction, the paragraph on the codings in Limitations, and the first paragraph of the Conclusion. The abstract was not changed.

Review of the Introduction by the authors, applied on 27 November 2026:

- RQ1 also asks how the agent's method relates to the competition entries and the published work. The comparison is at the level of method families (Section 5.2), not of code. It is not a separate research question.
- RQ3 is reworded; its content is unchanged.
- The paper does not claim to be the first study of its kind. The first contribution states what the study does.
- A cost lower than the best known score is written as "better than" or "improves on", not "below", in the whole paper.
- The summary of the findings in the Introduction ends with the number of new best solutions (22 public, 29 hidden) and no longer carries the sentence on the missing control sessions. That limit stays in the abstract, Section 5.4, Limitations and the Conclusion.
- The caption of Figure 1 is short; the explanation of the toy instance is in the text.
- Keywords: "computational study" removed.

Status of the authors' read-through: the title, the Introduction (Section 1), Related Work (Section 2) and the Methodology (Section 3) are read and accepted, except Section 3.4 (Measures and statistical tests), which the first author will examine further. The Experimental Setting (Section 4) was read and accepted on 28 November 2026. Sections 5 to 7 and the appendices are still to be read. The abstract is a placeholder and is written last.

The subsection "Final solvers and code check" (formerly 3.4) was removed on 27 November 2026 by decision of the authors. Two of its facts are kept in Section 4.3. The subsection "Measures" was reduced to one paragraph at the start of Analysis on the same day. Analysis is now Section 3.4; earlier notes in this file and in EXPERIMENTS.md that say "Section 3.6" mean this subsection.

Pass against repetition on 28 November 2026, at the request of the authors, with removals only in Section 5 and after: statements that Section 5, the Limitations or Appendix B repeated from Sections 3 and 4, from a table, or from another paragraph of Section 5 were removed (about 400 words in Section 5). Two of them carry a limit: the answer to RQ3 no longer says that the study has no control sessions (this stays in Sections 3.3, 6 and 7), and the paragraph on the i22 specialist no longer says that the comparison was not planned (this stays in Section 3.4). The answer paragraphs of the four research questions, the Conclusion and the declarations were left as they are.

Rule for captions, from the review of Figure 1 and applied to all figures, the algorithm and the appendix tables on 27 November 2026: a caption is a short title with at most a key to the marks; how to read the figure and what it shows is in the text.
