#!/usr/bin/env python3
"""Analysis of the main experiment (EXPERIMENTS.md, "Measures" and "Analysis", questions Q2-Q6).

Input: results/main/scores.csv, written by merge_main.py: one row per run of the 40 final solvers
on the 60 instances with seeds 1-10. Also the best known scores of 29 October 2026, the best
results under the competition rules and the finalists' published runs (baselines/).

usage: analyze_main.py [--scores FILE] [--out DIR] [--permutations N]
  writes <out>/solver_instance.csv   per solver and instance: feasibility, cost statistics, gap, rank
         <out>/solvers.csv           per solver: mean rank, mean gap and feasibility on each instance
                                     set, competition rank and place among the finalists
         <out>/best_runs.csv         best run per instance over all solvers, against the best known
         <out>/summary.md            the tables and tests of Q2-Q6

Definitions (fixed before the results were merged):
- An infeasible run counts as worse than any feasible one. The median cost of a solver on an
  instance is the median over its 10 runs, so it is undefined (infinite) when 5 or more of the
  runs are infeasible.
- Gap: 100 x (median cost - best known) / best known. It is undefined when the median is. A mean
  gap is taken over the instances where it is defined, and the number of instances left out is
  reported with it.
- Rank: position among the solvers compared on an instance by median cost, average rank for ties;
  solvers without a median share the last ranks.
- All tests are two-sided. The Mann-Whitney and Wilcoxon signed-rank p-values are exact
  permutation p-values computed from the observed ranks (ties included). The specialisation test
  and the Spearman correlation use random permutations with a fixed seed; their p-values are
  (count + 1) / (permutations + 1).
- Quartiles use the inclusive method (statistics.quantiles).
Only the Python standard library is used.
"""
import argparse
import collections
import csv
import math
import pathlib
import random
import re
import statistics as st
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from analyze import load_finalists, ranks as competition_ranks   # noqa: E402  the IHTC-2024 ranking

ROOT = pathlib.Path(__file__).resolve().parent.parent
INF = float("inf")
SEED = 20261107
SETS = ("public", "hidden")


# ---------------------------------------------------------------- statistics

def avg_ranks(values):
    """Ranks 1..n in ascending order, average rank for ties; in the order of `values`."""
    order = sorted(range(len(values)), key=lambda i: values[i])
    out = [0.0] * len(values)
    i = 0
    while i < len(order):
        j = i
        while j + 1 < len(order) and values[order[j + 1]] == values[order[i]]:
            j += 1
        for k in range(i, j + 1):
            out[order[k]] = (i + j) / 2 + 1
        i = j + 1
    return out


def quartiles(v):
    """min, Q1, median, Q3, max."""
    if len(v) == 1:
        return (v[0],) * 5
    q1, q2, q3 = st.quantiles(v, n=4, method="inclusive")
    return min(v), q1, q2, q3, max(v)


def mann_whitney(a, b):
    """Exact two-sided permutation test on the rank sum of `a` in the pooled sample.
    Returns (p, share of (x in a, y in b) pairs with x < y, ties counted half)."""
    r2 = [round(2 * r) for r in avg_ranks(a + b)]              # doubled ranks are integers
    obs = sum(r2[:len(a)])
    dp = [collections.Counter() for _ in range(len(a) + 1)]    # dp[k][s]: subsets of size k with sum s
    dp[0][0] = 1
    for v in r2:
        for k in range(len(a), 0, -1):
            for s, c in dp[k - 1].items():
                dp[k][s + v] += c
    mean2 = len(a) * (len(r2) + 1)                             # doubled expected rank sum
    total = math.comb(len(r2), len(a))
    extreme = sum(c for s, c in dp[len(a)].items() if abs(s - mean2) >= abs(obs - mean2))
    lower = sum((x < y) + 0.5 * (x == y) for x in a for y in b) / (len(a) * len(b))
    return extreme / total, lower


def signed_diff(x, y):
    """x - y, with two undefined (infinite) values counted as equal."""
    return 0.0 if x == y else x - y


def wilcoxon(diffs):
    """Exact two-sided permutation test of the signed-rank sum. Zero differences are dropped;
    infinite differences get the highest ranks. Returns (p, number of non-zero differences)."""
    d = [x for x in diffs if x != 0]
    if not d:
        return 1.0, 0
    r2 = [round(2 * r) for r in avg_ranks([abs(x) for x in d])]
    obs = sum(r for r, x in zip(r2, d) if x > 0)
    dist = collections.Counter({0: 1})
    for v in r2:
        new = collections.Counter()
        for s, c in dist.items():
            new[s] += c
            new[s + v] += c
        dist = new
    total = sum(r2)
    extreme = sum(c for s, c in dist.items() if abs(2 * s - total) >= abs(2 * obs - total))
    return extreme / 2 ** len(d), len(d)


def holm(ps):
    """Holm-adjusted p-values, in the order given."""
    order = sorted(range(len(ps)), key=lambda i: ps[i])
    out, running = [0.0] * len(ps), 0.0
    for k, i in enumerate(order):
        running = max(running, min(1.0, (len(ps) - k) * ps[i]))
        out[i] = running
    return out


def pearson(x, y):
    mx, my = st.mean(x), st.mean(y)
    sxy = sum((a - mx) * (b - my) for a, b in zip(x, y))
    sxx, syy = sum((a - mx) ** 2 for a in x), sum((b - my) ** 2 for b in y)
    return sxy / math.sqrt(sxx * syy) if sxx > 0 and syy > 0 else 0.0


def spearman(x, y, permutations, rng):
    rx, ry = avg_ranks(x), avg_ranks(y)
    rho = pearson(rx, ry)
    count = 0
    for _ in range(permutations):
        rng.shuffle(ry)
        count += abs(pearson(rx, ry)) >= abs(rho) - 1e-12
    return rho, (count + 1) / (permutations + 1)


# ---------------------------------------------------------------- helpers

def read_csv(path):
    with open(path, newline="") as f:
        return list(csv.DictReader(f))


def write_csv(path, rows):
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, list(rows[0]), lineterminator="\n")
        w.writeheader()
        w.writerows(rows)


def fmt(x, digits=2):
    if x is None or x == INF:
        return "-"
    return f"{x:.{digits}f}"


def pval(p):
    return "< 0.0001" if p < 0.0001 else f"{p:.4f}"


def five(v, digits=2):
    lo, q1, med, q3, hi = quartiles(v)
    return f"{fmt(med, digits)} | {fmt(q1, digits)} to {fmt(q3, digits)} | {fmt(lo, digits)} to {fmt(hi, digits)}"


def table(header, rows):
    return ["| " + " | ".join(header) + " |", "|" + "---|" * len(header),
            *("| " + " | ".join(str(c) for c in r) + " |" for r in rows), ""]


def revalidate(validator, server, solver, inst, seed, recorded):
    """Run the official validator on the stored solution file and compare with the recorded cost."""
    sol = ROOT / "results" / "main" / server / "solutions" / solver / f"{inst}_s{seed}.json"
    folder = ROOT / ("hidden" if inst.startswith("m") else "workspace_template/instances")
    if not validator.exists() or not sol.exists():
        return "not checked (validator or solution file missing)"
    text = subprocess.run([str(validator), str(folder / f"{inst}.json"), str(sol)],
                          capture_output=True, text=True, timeout=120).stdout
    viol, cost = re.search(r"Total violations = (\d+)", text), re.search(r"Total cost = (\d+)", text)
    if not (viol and cost):
        return "validator gave no verdict"
    same = int(viol.group(1)) == 0 and int(cost.group(1)) == int(recorded)
    return f"violations {viol.group(1)}, cost {cost.group(1)}: " + ("confirmed" if same else "DIFFERS FROM THE RECORD")


# ---------------------------------------------------------------- analysis

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--scores", default=str(ROOT / "results/main/scores.csv"))
    p.add_argument("--out", default=str(ROOT / "results/main/summary"))
    p.add_argument("--permutations", type=int, default=100_000)
    a = p.parse_args()
    out = pathlib.Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    rng = random.Random(SEED)

    rows = read_csv(a.scores)
    runs = collections.defaultdict(dict)                     # (solver, instance) -> seed -> cost or INF
    kind, session, set_of, server_of = {}, {}, {}, {}
    for r in rows:
        cost = float(r["cost"]) if r["feasible"] == "True" and r["cost"] else INF
        runs[(r["solver"], r["instance"])][int(r["seed"])] = cost
        kind[r["solver"]], session[r["solver"]] = r["kind"], r["session"]
        set_of[r["instance"]], server_of[r["instance"]] = r["set"], r["server"]
    solvers = sorted(kind, key=lambda s: (kind[s] != "specialist", s))
    spec = [s for s in solvers if kind[s] == "specialist"]
    gen = [s for s in solvers if kind[s] == "generalist"]
    inst = {name: sorted(i for i in set_of if set_of[i] == name) for name in SETS}
    bad = [k for k in ((s, i) for s in solvers for i in set_of) if len(runs.get(k, {})) != 10]
    if bad or len(spec) != 30 or len(gen) != 10 or any(len(inst[n]) != 30 for n in SETS):
        sys.exit(f"incomplete input: {len(spec)} specialists, {len(gen)} generalists, "
                 f"{len(inst['public'])} public and {len(inst['hidden'])} hidden instances, "
                 f"{len(bad)} solver-instance pairs without 10 runs (first: {bad[:3]})")

    best_known = {r["instance"]: float(r["cost"]) for r in read_csv(ROOT / "baselines/upper_bounds_20261029.csv")}
    under_rules = {r["instance"]: float(r["cost"]) for r in read_csv(ROOT / "baselines/best_under_rules.csv")}

    median = {k: st.median(v.values()) for k, v in runs.items()}
    gap = {k: None if m == INF else 100 * (m - best_known[k[1]]) / best_known[k[1]] for k, m in median.items()}
    rank = {}                                                # among the 40 solvers
    for i in set_of:
        for s, r in zip(solvers, avg_ranks([median[(s, i)] for s in solvers])):
            rank[(s, i)] = r

    md = ["# Main experiment: results", "",
          f"Input: `{pathlib.Path(a.scores).name}`, {len(rows)} runs: {len(solvers)} solvers "
          f"({len(spec)} specialists, {len(gen)} generalists) x {len(set_of)} instances x 10 seeds. "
          f"Feasible runs: {sum(c < INF for v in runs.values() for c in v.values())}. "
          "Best known scores: snapshot of 29 October 2026. Definitions and tests are in the "
          "header of `harness/analyze_main.py`.", ""]

    # ---- per solver and instance
    si_rows = []
    for s in solvers:
        for i in sorted(set_of):
            feas = [c for c in runs[(s, i)].values() if c < INF]
            si_rows.append({
                "solver": s, "kind": kind[s], "instance": i, "set": set_of[i], "server": server_of[i],
                "feasible_runs": len(feas),
                "cost_min": int(min(feas)) if feas else "", "cost_median": fmt(median[(s, i)], 1) if median[(s, i)] < INF else "",
                "cost_mean": fmt(st.mean(feas), 1) if feas else "", "cost_sd": fmt(st.stdev(feas), 1) if len(feas) > 1 else "",
                "cost_max": int(max(feas)) if feas else "", "best_known": int(best_known[i]),
                "gap_pct": fmt(gap[(s, i)], 3) if gap[(s, i)] is not None else "", "rank_of_40": rank[(s, i)],
            })
    write_csv(out / "solver_instance.csv", si_rows)

    # ---- per solver: mean rank, mean gap, feasibility
    mean_rank = {(s, n): st.mean(rank[(s, i)] for i in inst[n]) for s in solvers for n in SETS}
    gaps = {(s, n): [gap[(s, i)] for i in inst[n] if gap[(s, i)] is not None] for s in solvers for n in SETS}
    mean_gap = {k: st.mean(v) if v else None for k, v in gaps.items()}
    feas_rate = {(s, n): sum(c < INF for i in inst[n] for c in runs[(s, i)].values()) / 300 for s in solvers for n in SETS}

    # ---- Q6: each solver as a sixth entrant among the finalists (hidden instances)
    fin = load_finalists()
    for i, rs in fin.items():
        got = competition_ranks([(t, c) for t, c, _ in rs])
        assert all(abs(g - pr) < 1e-9 for g, (_, _, pr) in zip(got, rs)), f"published ranks not reproduced on {i}"
    teams = sorted({t for rs in fin.values() for t, _, _ in rs})
    published = {t: st.mean(pr for rs in fin.values() for tt, _, pr in rs if tt == t) for t in teams}
    comp_rank, place, finalists_with = {}, {}, {}
    for s in solvers:
        per = collections.defaultdict(list)
        for i in inst["hidden"]:
            pool = [(t, c) for t, c, _ in fin[i]] + [(s, None if c == INF else c) for c in runs[(s, i)].values()]
            for (m, _), r in zip(pool, competition_ranks(pool)):
                per[m].append(r)
        mean = {m: st.mean(v) for m, v in per.items()}
        comp_rank[s], finalists_with[s] = mean[s], {t: mean[t] for t in teams}
        place[s] = 1 + sum(mean[t] < mean[s] for t in teams)

    write_csv(out / "solvers.csv", [{
        "solver": s, "kind": kind[s],
        **{f"{n}_{k}": v for n in SETS for k, v in (
            ("mean_rank", fmt(mean_rank[(s, n)], 2)), ("mean_gap_pct", fmt(mean_gap[(s, n)], 3)),
            ("instances_without_gap", 30 - len(gaps[(s, n)])), ("feasible_rate", fmt(feas_rate[(s, n)], 4)))},
        "competition_rank": fmt(comp_rank[s], 2), "place_of_6": place[s],
    } for s in solvers])

    md += ["## All solvers", ""]
    md += table(["Solver", "Mean rank public", "Mean rank hidden", "Mean gap public (%)", "Mean gap hidden (%)",
                 "Feasible public", "Feasible hidden", "Competition rank", "Place of 6"],
                [[s, fmt(mean_rank[(s, "public")]), fmt(mean_rank[(s, "hidden")]),
                  fmt(mean_gap[(s, "public")]) + (f" ({30 - len(gaps[(s, 'public')])} left out)" if len(gaps[(s, "public")]) < 30 else ""),
                  fmt(mean_gap[(s, "hidden")]) + (f" ({30 - len(gaps[(s, 'hidden')])} left out)" if len(gaps[(s, "hidden")]) < 30 else ""),
                  f"{100 * feas_rate[(s, 'public')]:.1f}%", f"{100 * feas_rate[(s, 'hidden')]:.1f}%",
                  fmt(comp_rank[s]), place[s]] for s in solvers])

    # ---- Q2: specialisation (specialists on the public instances)
    md += ["## Q2. Specialisation", ""]
    own = {session[s]: s for s in spec}                      # focus instance -> its specialist
    rank30 = {}
    for i in inst["public"]:
        for s, r in zip(spec, avg_ranks([median[(s, i)] for s in spec])):
            rank30[(s, i)] = r
    focus = inst["public"]
    own_ranks = [rank30[(own[i], i)] for i in focus]
    obs_sum, obs_first = sum(own_ranks), sum(r == 1 for r in own_ranks)
    null_sums, le, ge = [], 0, 0
    for _ in range(a.permutations):
        perm = spec[:]
        rng.shuffle(perm)
        pr = [rank30[(perm[k], i)] for k, i in enumerate(focus)]
        null_sums.append(sum(pr))
        le += sum(pr) <= obs_sum
        ge += sum(r == 1 for r in pr) >= obs_first
    adv = []
    for i in focus:
        others = [gap[(s, i)] for s in spec if s != own[i] and gap[(s, i)] is not None]
        if gap[(own[i], i)] is not None and others:
            adv.append(gap[(own[i], i)] - st.median(others))
    md += table(["Measure", "Observed", "Under the null", "p"],
                [["Mean rank of the own specialist on its focus instance (1 = best of 30)", fmt(obs_sum / 30, 1),
                  fmt(st.mean(null_sums) / 30, 1), pval((le + 1) / (a.permutations + 1))],
                 ["Own specialists ranked first", obs_first, "", pval((ge + 1) / (a.permutations + 1))]])
    md += [f"{a.permutations:,} permutations of the focus instances among the specialists, seed {SEED}. "
           "The first p-value is for a rank sum at most the observed one, the second for at least as many first places "
           "(the tests of the plan, one-sided by construction).", "",
           f"Own specialist's gap minus the median gap of the other 29 specialists on the same instance: "
           f"median {st.median(adv):+.2f} points, mean {st.mean(adv):+.2f}, lower (better) on "
           f"{sum(x < 0 for x in adv)} of {len(adv)} instances.", "",
           "Own specialist's rank per instance: " + ", ".join(f"{i} {r:g}" for i, r in zip(focus, own_ranks)) + ".", ""]
    write_csv(out / "specialists_public_gap.csv", [
        {"solver": s, **{i: fmt(gap[(s, i)], 3) if gap[(s, i)] is not None else "" for i in focus}} for s in spec])

    # ---- Q3: generalists against specialists
    md += ["## Q3. Generalists against specialists", "", "### Groups: mean rank among the 40 solvers", ""]
    q3 = []
    for n in SETS:
        g, s_ = [mean_rank[(s, n)] for s in gen], [mean_rank[(s, n)] for s in spec]
        pv, lower = mann_whitney(g, s_)
        q3.append([n, five(g).split(" | ")[0], five(g).split(" | ")[1], five(s_).split(" | ")[0], five(s_).split(" | ")[1],
                   pval(pv), f"{100 * lower:.1f}%"])
    md += table(["Instances", "Generalists: median", "interquartile range", "Specialists: median", "interquartile range",
                 "Mann-Whitney p", "Pairs in which the generalist has the lower mean rank"], q3)
    md += ["### Pairs: each generalist against the specialist built for each public instance", ""]
    pair_rows, ps = [], []
    for g in gen:
        d = [signed_diff(median[(g, i)], median[(own[i], i)]) for i in focus]
        pv, n_used = wilcoxon(d)
        ps.append(pv)
        pair_rows.append([g, sum(x < 0 for x in d), sum(x == 0 for x in d), sum(x > 0 for x in d), n_used, pv])
    for r, adj in zip(pair_rows, holm(ps)):
        r[5:] = [pval(r[5]), pval(adj)]
    md += table(["Generalist", "Wins", "Ties", "Losses", "Pairs in the test", "Wilcoxon p", "Holm-adjusted p"], pair_rows)
    md += ["A win means a lower median cost than the specialist of that instance, on that instance.", ""]

    # ---- Q4: variation between identical sessions
    md += ["## Q4. Variation between the ten generalist sessions", ""]
    md += table(["Measure", "Instances", "Median", "Interquartile range", "Range"],
                [[name, n, *five([d[(s, n)] for s in gen if d[(s, n)] is not None]).split(" | ")]
                 for name, d in (("Mean rank among the 40", mean_rank), ("Mean gap (%)", mean_gap)) for n in SETS]
                + [["Competition rank", "hidden", *five([comp_rank[s] for s in gen]).split(" | ")]])
    q4 = []
    for n in SETS:
        between, within = [], []
        for i in inst[n]:
            meds = [median[(s, i)] for s in gen]
            sds = [st.stdev(v) for v in ([c for c in runs[(s, i)].values() if c < INF] for s in gen) if len(v) > 1]
            if all(m < INF for m in meds) and sds:
                between.append(100 * st.stdev(meds) / best_known[i])
                within.append(100 * st.mean(sds) / best_known[i])
        q4.append([n, len(between), fmt(st.mean(between), 3), fmt(st.mean(within), 3)])
    md += table(["Instances", "Instances used", "Between sessions: SD of the 10 generalists' median costs (% of best known)",
                 "Between seeds: mean SD of one generalist's 10 runs (% of best known)"], q4)
    md += ["Both columns are means over the instances.", ""]

    # ---- Q5: unseen instances
    md += ["## Q5. Public against hidden instances", ""]
    rho, p_rho = spearman([mean_rank[(s, "public")] for s in solvers], [mean_rank[(s, "hidden")] for s in solvers],
                          a.permutations, rng)
    change = {s: mean_rank[(s, "hidden")] - mean_rank[(s, "public")] for s in solvers}
    pv, lower = mann_whitney([change[s] for s in gen], [change[s] for s in spec])
    md += [f"Spearman correlation between the mean rank on the public and on the hidden instances, 40 solvers: "
           f"{rho:.3f} (p {pval(p_rho)}, {a.permutations:,} permutations).", "",
           "Change in mean rank among the 40, hidden minus public (negative = relatively better on the hidden instances):", ""]
    md += table(["Kind", "Median", "Interquartile range", "Range"],
                [["Generalists", *five([change[s] for s in gen]).split(" | ")],
                 ["Specialists", *five([change[s] for s in spec]).split(" | ")]])
    md += [f"Mann-Whitney test of the change, generalists against specialists: p {pval(pv)}.", ""]
    md += table(["Kind", "Instances", "Solvers with every run feasible", "Lowest feasibility rate", "Infeasible runs"],
                [[k, n, sum(feas_rate[(s, n)] == 1 for s in grp), f"{100 * min(feas_rate[(s, n)] for s in grp):.1f}%",
                  sum(c == INF for s in grp for i in inst[n] for c in runs[(s, i)].values())]
                 for k, grp in (("Generalists", gen), ("Specialists", spec)) for n in SETS])

    # ---- Q6: quality
    md += ["## Q6. Against the state of the art", "", "### Gap to the best known score (%), mean over the 30 instances", ""]
    md += table(["Kind", "Instances", "Median", "Interquartile range", "Range", "Solvers left out"],
                [[k, n, *five([mean_gap[(s, n)] for s in grp if mean_gap[(s, n)] is not None]).split(" | "),
                  sum(mean_gap[(s, n)] is None for s in grp)]
                 for k, grp in (("Generalists", gen), ("Specialists", spec)) for n in SETS])
    md += ["### As a sixth entrant among the IHTC-2024 finalists (hidden instances)", "",
           "Published mean ranks of the five finalists among themselves: "
           + ", ".join(f"{t} {published[t]:.2f}" for t in sorted(teams, key=published.get)) + ". "
           "Each solver joins the pool alone with its 10 runs per instance; all mean ranks then change, and the "
           "solver's place is counted among the six.", ""]
    md += table(["Kind", "Competition rank: median", "interquartile range", "range", *[f"Place {k}" for k in range(1, 7)]],
                [[k, *five([comp_rank[s] for s in grp]).split(" | "), *[sum(place[s] == q for s in grp) for q in range(1, 7)]]
                 for k, grp in (("Generalists", gen), ("Specialists", spec))])
    best = min(solvers, key=comp_rank.get)
    md += [f"Best single solver (secondary result): {best}, competition rank {comp_rank[best]:.2f}, place {place[best]} of 6; "
           "in that pool the finalists have "
           + ", ".join(f"{t} {finalists_with[best][t]:.2f}" for t in sorted(teams, key=finalists_with[best].get)) + ".", ""]

    md += ["### Best run per instance over all 40 solvers (secondary result)", "",
           "The best of 400 runs per instance, against 10 runs of each finalist.", ""]
    validator = ROOT / "work" / "bin" / "validator"
    best_rows, below = [], []
    for i in sorted(set_of):
        cost, s, seed = min((c, s, seed) for s in solvers for seed, c in runs[(s, i)].items())
        n_below = sum(c < best_known[i] for s2 in solvers for c in runs[(s2, i)].values())
        row = {"instance": i, "set": set_of[i], "best_cost": int(cost) if cost < INF else "", "solver": s, "seed": seed,
               "best_known": int(best_known[i]), "best_under_rules": int(under_rules[i]),
               "diff_to_best_known_pct": fmt(100 * (cost - best_known[i]) / best_known[i], 3),
               "runs_below_best_known": n_below,
               "medians_below_best_known": sum(median[(s2, i)] < best_known[i] for s2 in solvers), "revalidation": ""}
        if cost < best_known[i]:
            row["revalidation"] = revalidate(validator, server_of[i], s, i, seed, cost)
            below.append(row)
        best_rows.append(row)
    write_csv(out / "best_runs.csv", best_rows)
    md += table(["Instances", "Best run below the best known", "equal to it", "above it", "Best run below the best under the rules",
                 "Runs below the best known"],
                [[n, *[sum(cmp(float(r["best_cost"] or INF), r["best_known"]) for r in best_rows if r["set"] == n)
                       for cmp in (lambda c, b: c < b, lambda c, b: c == b, lambda c, b: c > b)],
                  sum(float(r["best_cost"] or INF) < r["best_under_rules"] for r in best_rows if r["set"] == n),
                  sum(r["runs_below_best_known"] for r in best_rows if r["set"] == n)] for n in SETS])
    if below:
        md += ["Instances with a run below the best known score:", ""]
        md += table(["Instance", "Best run", "Solver", "Seed", "Best known", "Difference", "Runs below", "Solvers with median below",
                     "Official validator on the stored solution"],
                    [[r["instance"], r["best_cost"], r["solver"], r["seed"], r["best_known"], r["diff_to_best_known_pct"] + "%",
                      r["runs_below_best_known"], r["medians_below_best_known"], r["revalidation"]] for r in below])

    (out / "summary.md").write_text("\n".join(md) + "\n")
    print("\n".join(md))


if __name__ == "__main__":
    main()
