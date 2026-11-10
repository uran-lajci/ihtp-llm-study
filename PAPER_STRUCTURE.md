# Paper structure

Version of 10 November 2026. The experiment behind the paper is in [EXPERIMENTS.md](EXPERIMENTS.md).

## What kind of paper

- **Type.** A computational study, submitted as an original research article. The subject is a coding agent as an algorithm designer. The Integrated Healthcare Timetabling Problem is the test bed, not the subject.
- **Journal.** Operations Research Forum (Springer). It is a hybrid journal: publish through the subscription route, which has no fee, and do not choose open access. Confirm this on the journal's "How to publish with us" page before submitting; the page could not be opened when this file was written.
- **Author.** Uran Lajçi, University of Prishtina and Care Software.

**Working title:** *From an empty repository to competition-level solvers: a computational study of a coding agent as algorithm designer.*

## What the paper does not contain

- No formal definition of the problem. One paragraph in plain words, then a reference to the IHTC-2024 problem specification.
- No literature review and no related-work section. One paragraph in the introduction places the study next to other work on language models that write optimisation algorithms.
- No description of methods from the literature on this problem, and no claim of a new method for it.
- Nothing that was not done in this repository.

## The claim

Given a problem description, a validator, 30 instances and one hour, with no method named in the prompt, the agent produces a working solver. The paper measures what it builds, whether building on one instance specialises the solver, whether a second stage that merges the specialists gives a better solver, how much repeated sessions differ, and how the solvers compare with the IHTC-2024 finalists on instances the agent never saw.

The solvers are not the contribution; the agent wrote them. The contribution is the measurement.

## Sections

| # | Section | Content | Source |
|---|---|---|---|
| 1 | Introduction | The question; why a competition problem with hidden instances and published finalist runs is a good test bed; the test-bed paragraph; the positioning paragraph; the six questions; a summary of the findings | |
| 2 | Study design | | |
| 2.1 | Agent and environment | Model, Claude Code version, tools, sandbox without internet, what the workspace held and what it did not | README.md, METHOD.md §1 |
| 2.2 | Specialist sessions | 30 sessions of one hour, one focus instance each; the prompt in full; the rule for the final solver | METHOD.md §1–3 |
| 2.3 | Generalist sessions | 10 sessions of four hours with one prompt; the 30 specialists and the score table as input, and where that table came from | METHOD.md §4, `prompts/general_prompt.md` |
| 2.4 | Evaluation | 40 solvers × 60 instances × 10 seeds under the competition rules; six servers, one instance per server; speed check; disturbed runs | EXPERIMENTS.md |
| 2.5 | Measures and tests | Median cost, gap, rank, competition rank; the tests for Q2–Q6 | EXPERIMENTS.md, "Measures" and "Analysis" |
| 3 | Results | | |
| 3.1 | The sessions | Length, commits, tool calls, tokens and cost of the 40 sessions; how the agent worked | `sessions/*/session.json`, METHOD.md §2 and §4 |
| 3.2 | What the agent builds (Q1) | The common design of the 30 specialists; what varies; how a solver changes from first to last commit | `analysis/a2/`, `results/analysis/` |
| 3.3 | Specialisation (Q2) | Own specialist against the other 29 on each public instance; permutation test | `results/main/` |
| 3.4 | Generalists against specialists (Q3) | Mean ranks of the two groups on public and hidden instances; each generalist against the specialist of each instance | `results/main/` |
| 3.5 | Repeated sessions (Q4) | Spread of the 10 generalists against the spread between seeds | `results/main/` |
| 3.6 | Unseen instances (Q5) | Public against hidden mean rank of every solver; feasibility on hidden instances | `results/main/` |
| 3.7 | Against the state of the art (Q6) | Each solver as a sixth entrant among the finalists; gap to the best known scores; runs below the best known scores | `results/main/`, `baselines/` |
| 4 | Threats to validity | See below | |
| 5 | Conclusion | What the study shows about the agent, what it does not show, what a practitioner can take from it | |
| | Declarations | Data and code availability (this repository and an archived copy); use of AI tools; no competing interests | |

## Tables and figures

| | Content | Section |
|---|---|---|
| Table 1 | The two kinds of session: number, time limit, input, prompt goal | 2 |
| Table 2 | The sessions in numbers: length, commits, tool calls, tokens, cost | 3.1 |
| Table 3 | Design of the 30 specialists: what all share, what varies, how many | 3.2 |
| Figure 1 | Heat map, 30 specialists × 30 public instances, gap to the best known score, with the focus instances on the diagonal | 3.3 |
| Table 4 | Specialisation test | 3.3 |
| Figure 2 | Mean rank of each of the 40 solvers on the public and on the hidden instances, generalists and specialists marked | 3.4–3.6 |
| Table 5 | Hidden instances: competition rank and place among the six, as median and interquartile range over the generalists and over the specialists, next to the five finalists | 3.7 |
| Table 6 | Runs below the best known scores, per instance | 3.7 |

The per-run data, the speed check and the count of disturbed runs go into the supplementary material.

## Threats to validity

- **Training data.** The model may have seen published work on this problem. The network was blocked, but that does not rule it out. The paper's claim is about what the agent produces in this setting, not about whether it invented the method.
- **One model, one prompt per kind of session.** The results hold for Claude Opus 5.5 in Claude Code with these prompts. The 10 generalist sessions measure the variation between repeated sessions; the specialist sessions were run once per instance.
- **No control for the second stage.** The generalists had more time, the specialists as input and a different goal. The study cannot separate these.
- **The same model coded the solvers it wrote.** The codings in section 3.2 were made by the same model in separate sessions; a person checks 20% of them.
- **Public instances were visible during development.** The hidden instances were not; the main comparison uses them.

## Open decisions

1. Whether to code the 10 generalists with the same codebook as the specialists, to describe what they took from the specialists. This needs ten analysis sessions and no solver runs.
2. Whether to add the organisers' later published method as a second reference on the hidden instances, next to the five finalists. It needs its published per-instance results typed into a table.
3. Whether to report the 17 solutions the organisers accepted on 2 November 2026 as new best known scores. They came from runs on the earlier server, which are otherwise not used.
4. Length limit and required declarations: to read in the journal's submission guidelines.

## Order of writing

1. Sections 2.1–2.3 and 3.1–3.2 now: they need no run.
2. Section 2.4 after the `speed` and `smoke` stages, when the servers' facts are known.
3. Sections 3.3–3.7 after `main` and the merge.
4. Introduction, threats, conclusion and abstract last.
