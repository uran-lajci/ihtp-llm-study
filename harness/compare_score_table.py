#!/usr/bin/env python3
"""Compare the score table that the generalist sessions received with the main experiment.

The table (general_reference/scores.csv) holds 9,000 runs of the 30 specialists on the
30 public instances, made on the earlier server. The main experiment (results/main/scores.csv)
holds the same 9,000 combinations, run again on the six servers. This script reports how
far the two agree. It is descriptive and was added on 27 November 2026 (EXPERIMENTS.md,
"Deviations"). Output: results/main/summary/score_table_comparison.txt

Usage: python3 harness/compare_score_table.py
"""
import collections
import csv
import pathlib
import statistics as st

ROOT = pathlib.Path(__file__).resolve().parent.parent


def load(path, main):
    runs = collections.defaultdict(list)          # (specialist, instance) -> costs of the feasible runs
    for r in csv.DictReader(open(path)):
        if main and not (r["kind"] == "specialist" and r["set"] == "public"):
            continue
        key = (r["session"] if main else r["solver"], r["instance"])
        runs[key]                                  # keep the pair even if no run is feasible
        if r["feasible"] == "True":
            runs[key].append(float(r["cost"]))
    return runs


def mean_ratio(runs, solvers):
    """Mean over the instances of (mean cost / best mean cost), over pairs with ten feasible runs."""
    best = {}
    for (s, i), v in runs.items():
        if len(v) == 10:
            best[i] = min(best.get(i, float("inf")), st.mean(v))
    return {s: st.mean(st.mean(runs[(s, i)]) / best[i] for i in best if len(runs[(s, i)]) == 10)
            for s in solvers}


def spearman(a, b):
    ra = {k: n for n, k in enumerate(sorted(a, key=a.get), 1)}
    rb = {k: n for n, k in enumerate(sorted(b, key=b.get), 1)}
    n = len(ra)
    return 1 - 6 * sum((ra[k] - rb[k]) ** 2 for k in ra) / (n * (n * n - 1))


def main():
    table = load(ROOT / "general_reference" / "scores.csv", main=False)
    exp = load(ROOT / "results" / "main" / "scores.csv", main=True)
    solvers = sorted({s for s, _ in table})
    same = sum((ROOT / "general_reference" / "solvers" / f"{s}.cpp").read_bytes()
               == (ROOT / "solvers" / f"{s}.cpp").read_bytes() for s in solvers)
    # Change of the median cost of a pair, for pairs with at least six feasible runs in both.
    change = sorted((st.median(exp[k]) - st.median(table[k])) / st.median(table[k]) * 100
                    for k in table if len(table[k]) >= 6 and len(exp[k]) >= 6)
    n = len(change)
    q = lambda p: change[int(p * (n - 1))]
    rt, re_ = mean_ratio(table, solvers), mean_ratio(exp, solvers)
    out = [
        "Score table of the generalist sessions against the main experiment (30 specialists, 30 public instances)",
        "",
        f"Solver sources identical in both: {same} of {len(solvers)}",
        f"Infeasible runs: {9000 - sum(map(len, table.values()))} in the table, {9000 - sum(map(len, exp.values()))} in the main experiment",
        f"Pairs with a median in both: {n} of {len(table)}",
        "Change of the median cost of a pair, main experiment against table, in per cent:",
        f"  min {change[0]:.2f}, first quartile {q(.25):.2f}, median {q(.5):.2f}, third quartile {q(.75):.2f}, max {change[-1]:.2f}",
        f"  higher in the main experiment: {sum(x > 0 for x in change) / n * 100:.1f}% of the pairs",
        f"  within 1%: {sum(abs(x) <= 1 for x in change) / n * 100:.1f}% of the pairs; within 2%: {sum(abs(x) <= 2 for x in change) / n * 100:.1f}%",
        "Specialists ranked by their mean cost relative to the best specialist of each instance:",
        f"  Spearman correlation between table and main experiment: {spearman(rt, re_):.3f}",
        f"  best four in the table: {', '.join(sorted(rt, key=rt.get)[:4])}",
        f"  best four in the main experiment: {', '.join(sorted(re_, key=re_.get)[:4])}",
    ]
    text = "\n".join(out) + "\n"
    (ROOT / "results" / "main" / "summary" / "score_table_comparison.txt").write_text(text)
    print(text, end="")


if __name__ == "__main__":
    main()
