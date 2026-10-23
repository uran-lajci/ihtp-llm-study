# Experiment plan

This plan covers the two evaluation experiments that follow the 30 development sessions described in [README.md](README.md). The sessions produce the solvers; Experiment 1 measures the final solvers on all 30 public instances, including the one each was developed for; Experiment 2 measures the final solvers on the hidden instances and compares them with the IHTC-2024 finalists.

## Development sessions (input to both experiments)

One session per public instance, 30 in total, each with one hour of wall-clock time and the unchanged prompt in [prompts/session_prompt.md](prompts/session_prompt.md). Each session yields a git history of solver versions (commits) and, after selection, one final solver.

| Batch | Instances | When |
|---|---|---|
| Pilot | i30 | 21 Oct 2026, done (8 commits, 48 min, $1.56) |
| Overnight | i01, i11, i13, i18, i19, i21, i25, i28 (drawn at random, seed 20261021) | night of 21–22 Oct 2026 |
| Remaining | the other 21 public instances | from 22 Oct 2026 |

Sessions run on the development laptop (AMD Ryzen 5 5600H), one at a time, with `harness/run_queue.sh`. The order of the remaining 21 is the instance order; it has no influence on the results because sessions are independent.

## Experiment 1: final solvers on the public instances

**Question.** How good is each session's final solver on the instance it was developed for, and how well does it carry over to the other 29 public instances?

**Design.** Only the final solver of each session is evaluated; the intermediate commits the agent made during the session are not run. The final solver is the one the agent leaves as its final version: the last commit in the session's history, as the session prompt defines it. Each of the 30 final solvers runs on each of the 30 public instances (i01–i30), 10 times with seeds 1–10, 600 s each, 4 threads. The official validator checks every solution.

| Factor | Levels |
|---|---|
| Solver | the final solver of each session (30) |
| Instance | all 30 public instances (the focus instance plus the 29 others) |
| Seed | 1–10 |
| Time limit | 600 s, hard kill at 605 s |

**Runs.** 30 × 30 × 10 = 9,000, of which 300 are the solvers on their own focus instance.

**Final-solver selection comes out of this experiment.** The selection rule in the README uses one 600 s run with seed 1 on the focus instance. For the agent's last commit, that run is the seed-1 run of Experiment 1. Only if the last commit does not build or its seed-1 run is infeasible does the harness walk back through the history, with one extra seed-1 run per earlier commit tried; the first commit that qualifies becomes the final solver and gets the full 30 × 10 runs. Fallbacks are reported per session.

**Measures.**
- *Per solver and instance:* builds (yes/no), feasibility rate over 10 seeds, cost (min, median, mean, standard deviation, max), gap to the best result under the competition rules and to the upper bound for that instance.
- *Own instance:* whether the final solver beats the best result under the rules on its focus instance (reported with the caveat that the agent developed and tuned on that instance, and that public-instance references come from the competition's first phase); whether the selection fell back to an earlier commit.
- *Own vs. other public instances:* each solver's gap on its focus instance vs. its gaps on the other 29 public instances.
- *Best per public instance:* best feasible run over all 30 solvers × 10 seeds vs. the best result under the rules, with the same best-of-300 caveat as in Experiment 2.
- *Spread across solvers:* distribution of feasibility rates and gaps over the public instances.

## Experiment 2: final solvers on the hidden instances

**Question.** Do the LLM-designed solvers beat the IHTC-2024 finalists on instances they have never seen?

**Starts only when** all 30 final solvers are selected (from Experiment 1) and every code review in `sessions/<id>/final/code_review.md` has a PASS or FAIL verdict.

**Design.** Each of the 30 final solvers runs on each of the 30 hidden instances (m01–m30), 10 times with seeds 1–10, 600 s each, 4 threads. Same conditions as Experiment 1.

**Runs.** 30 × 30 × 10 = 9,000.

**Measures.**
- *Per solver and instance:* feasibility rate, cost statistics, gap to the best result under the rules.
- *Ranking against the finalists (main result):* each solver joins the five finalists' published runs (10 per instance) and is ranked with the IHTC-2024 procedure (pooled ranks per instance, average ranks for ties, last rank for infeasible runs, mean rank over all runs). The procedure reproduces the published final ranks exactly. Reported: mean rank and place among six methods per solver; how many solvers place first.
- *Best per hidden instance (secondary):* best feasible run over all 30 solvers × 10 seeds vs. the best result under the rules; reported with the caveat that it takes the best of 300 runs against the finalists' 10.
- *Spread across solvers:* distribution of mean ranks and feasibility rates.
- *Focus vs. general performance:* each solver's gap on its own instance and on the other public instances (Experiment 1) vs. its gaps on the hidden instances.

## Calibration (same server, same conditions)

SDU-IMADA (2nd in the IHTC-2024 final, open source, pinned commit) runs on the 30 hidden instances with seeds 1–10, in the same 15-slot setup as Experiment 2. Its results are compared with its published final-round results to estimate how the server's hardware and the 15-way parallel load shift costs. Optionally also on the 30 public instances, to put Experiment 1 in the same perspective.

## Server

| Item | Setting |
|---|---|
| Cores | 60; 15 slots of 4 cores if they are physical cores, 7 slots if 30 physical cores with hyperthreading (one thread per physical core) |
| Software | Linux with bubblewrap and a systemd user session; g++ 13.3.0; Python 3; no Claude Code needed |
| Memory | ample; the i30 solver peaked under 6 MB, runs are capped at 8 GB |
| Configuration | `EVAL_SLOTS` in `config/versions.txt` set to the server's 15 (or 7) cpusets |

All runs of all three parts use the same slot layout, so every run sees the same parallel load.

## Time on the server

Each run takes about 610 s (600 s limit, kill margin, validation).

| Part | Runs | 15 slots | 7 slots |
|---|---|---|---|
| Experiment 1 | 9,000 (plus one run per fallback commit) | ~102 h | ~218 h |
| Calibration (hidden instances) | 300 | ~3.4 h | ~7.3 h |
| Calibration (public instances, optional) | 300 | ~3.4 h | ~7.3 h |
| Experiment 2 | 9,000 | ~102 h | ~218 h |
| **Total** | ~18,600 | **~8.8 days** | **~19 days** |

Order: Experiment 1 → code reviews → calibration → Experiment 2. Every part is resumable; an interrupted run is redone, never reused.

## Outputs

| Part | Location |
|---|---|
| Experiment 1 | `results/exp1/` (records, solutions, `scores.csv`), final selections in `sessions/<id>/final/` |
| Calibration | `results/calibration/` |
| Experiment 2 | `results/exp2/` (records, solutions, `scores.csv`) |
| Analysis | `results/summary/` |

## Changes to the harness before the server runs

1. A runner for Experiment 1 that builds each session's last commit, runs the seed-1 selection run on the focus instance first, falls back to earlier commits only when the selection rule requires it, and then schedules the solver × public instance × seed runs over the slots.
2. Final-solver selection read from the Experiment 1 seed-1 runs instead of separate runs.
3. Experiment 2 runner reading the selected solvers, writing to `results/exp2/`.
4. Version checks on the server that require g++ only, not Claude Code.
5. `analyze.py` extended with the Experiment 1 measures and the focus-vs-hidden comparison.

## Deviations from the original definition

- Final-solver selection runs on the server as part of Experiment 1, not on the development machine right after each session.
- Experiment 1 (final solvers on all 30 public instances) is an addition to the original evaluation. Intermediate commits are not evaluated.
- The i30 solver was given extra 600 s runs on i30 on the development machine before this plan (selection run and two per-commit runs); they are kept for reference and not used in the results.
