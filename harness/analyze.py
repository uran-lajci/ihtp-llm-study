#!/usr/bin/env python3
"""Compute the reported measures from the evaluation records.

usage: analyze.py [--scores results/scores.csv] [--out results/summary]

Ranking follows the IHTC-2024 final (problem description, Sec. 4.2, and the published
ihtc2024_fin_results.csv): per instance, all runs of all methods are ranked together by cost
(ascending, average rank for ties); an infeasible or missing run gets rank k, the number of
runs in the pool. A method's score is its mean rank over all its runs on all instances. The
script first checks that this reproduces the published ranks exactly.

Each LLM solver is ranked individually against the five finalists (finalists' 10 runs + the
solver's 10 runs per instance). The portfolio measure takes the best feasible run per hidden
instance over all solvers and compares it with the best result under the competition rules.
"""
import argparse
import collections
import csv
import json
import pathlib
import statistics as st

ROOT = pathlib.Path(__file__).resolve().parent.parent
HIDDEN = [f"m{i:02d}" for i in range(1, 31)]


def ranks(pool):
    """pool: list of (method, cost or None). Returns ranks in the same order."""
    k = len(pool)
    feas = sorted(c for _, c in pool if c is not None)
    first = {}
    for i, c in enumerate(feas):
        first.setdefault(c, i + 1)
    count = collections.Counter(feas)
    return [k if c is None else first[c] + (count[c] - 1) / 2 for _, c in pool]


def load_finalists():
    runs = collections.defaultdict(list)          # instance -> [(team, cost|None, published rank)]
    for r in csv.DictReader(open(ROOT / "baselines/finalists_results.csv")):
        inst = r["Instance"].removesuffix(".json")
        cost = int(r["cost"]) if int(r["violations"]) == 0 else None
        runs[inst].append((r["Institution"], cost, float(r["Rank"])))
    return runs


def load_baseline(name):
    return {r["instance"]: int(r["cost"]) for r in csv.DictReader(open(ROOT / "baselines" / name))}


def load_scores(path, seeds_expected=10):
    runs = collections.defaultdict(lambda: collections.defaultdict(list))   # solver -> inst -> [cost|None]
    for r in csv.DictReader(open(path)):
        cost = int(r["cost"]) if r["feasible"] == "True" and r["cost"] else None
        runs[r["solver"]][r["instance"]].append(cost)
    return runs


def write_csv(path, rows):
    if not rows:
        return
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, list(rows[0].keys()))
        w.writeheader()
        w.writerows(rows)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--scores", default=str(ROOT / "results/scores.csv"))
    p.add_argument("--out", default=str(ROOT / "results/summary"))
    p.add_argument("--runs", type=int, default=10, help="runs per solver and instance")
    a = p.parse_args()
    out = pathlib.Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    md = ["# Evaluation summary", ""]

    fin = load_finalists()
    for inst, rs in fin.items():
        got = ranks([(t, c) for t, c, _ in rs])
        assert all(abs(g - pr) < 1e-9 for g, (_, _, pr) in zip(got, rs)), f"rank reproduction failed on {inst}"
    teams = sorted({t for rs in fin.values() for t, _, _ in rs})
    md += ["Ranking procedure reproduces the published IHTC-2024 final ranks exactly.", ""]

    rules = load_baseline("best_under_rules.csv")
    ubs = load_baseline("upper_bounds.csv")
    llm = load_scores(a.scores) if pathlib.Path(a.scores).exists() else {}
    solvers = sorted(llm)

    # 1. Per solver x instance.
    rows = []
    for s in solvers:
        for inst in HIDDEN:
            cs = llm[s].get(inst, [])
            feas = [c for c in cs if c is not None]
            rows.append({
                "solver": s, "instance": inst, "runs": len(cs),
                "feasible_rate": round(len(feas) / a.runs, 3),
                "cost_min": min(feas) if feas else "", "cost_median": st.median(feas) if feas else "",
                "cost_mean": round(st.mean(feas), 1) if feas else "",
                "cost_sd": round(st.stdev(feas), 1) if len(feas) > 1 else "",
                "cost_max": max(feas) if feas else "",
                "best_under_rules": rules[inst],
                "gap_min_pct": round(100 * (min(feas) - rules[inst]) / rules[inst], 2) if feas else "",
                "gap_mean_pct": round(100 * (st.mean(feas) - rules[inst]) / rules[inst], 2) if feas else "",
            })
    write_csv(out / "per_solver_instance.csv", rows)

    # 2. Each solver ranked individually against the finalists.
    rank_rows = []
    for s in solvers:
        per_method = collections.defaultdict(list)
        for inst in HIDDEN:
            cs = (llm[s].get(inst, []) + [None] * a.runs)[:a.runs]     # missing runs count as infeasible
            pool = [(t, c) for t, c, _ in fin[inst]] + [(s, c) for c in cs]
            for (m, _), r in zip(pool, ranks(pool)):
                per_method[m].append(r)
        mean = {m: st.mean(v) for m, v in per_method.items()}
        order = sorted(mean, key=mean.get)
        place = 1 + sum(mean[m] < mean[s] for m in mean)          # ties resolve against the solver
        rank_rows.append({"solver": s, "mean_rank": round(mean[s], 3), "place": place,
                          "of": len(order), "beats": ";".join(m for m in order if mean[m] > mean[s]),
                          **{f"mean_rank_{t}": round(mean[t], 3) for t in teams}})
    rank_rows.sort(key=lambda r: r["mean_rank"])
    write_csv(out / "ranking_vs_finalists.csv", rank_rows)

    # 3. Portfolio: best run per hidden instance over all LLM solvers.
    port = []
    for inst in HIDDEN:
        best = None
        for s in solvers:
            for c in llm[s].get(inst, []):
                if c is not None and (best is None or c < best[0]):
                    best = (c, s)
        fin_best = min((c for _, c, _ in fin[inst] if c is not None), default=None)
        port.append({
            "instance": inst, "best_llm_cost": best[0] if best else "", "best_llm_solver": best[1] if best else "",
            "best_finalist_run": fin_best, "best_under_rules": rules[inst], "upper_bound": ubs[inst],
            "new_best_under_rules": bool(best and best[0] < rules[inst]),
            "below_upper_bound": bool(best and best[0] < ubs[inst]),
        })
    write_csv(out / "portfolio_best.csv", port)

    # 4. Spread across solvers.
    if rank_rows:
        mrs = [r["mean_rank"] for r in rank_rows]
        fr = [st.mean(r["feasible_rate"] for r in rows if r["solver"] == s) for s in solvers]
        md += [f"Solvers evaluated: {len(solvers)}", "",
               f"Mean rank against the finalists (lower is better; pool of {50 + a.runs} runs per instance): "
               f"min {min(mrs):.2f}, median {st.median(mrs):.2f}, max {max(mrs):.2f}",
               f"Solvers placing 1st: {sum(r['place'] == 1 for r in rank_rows)}; "
               f"placing above the last finalist: {sum(r['place'] < r['of'] for r in rank_rows)}",
               f"Feasibility rate per solver: min {min(fr):.2f}, median {st.median(fr):.2f}, max {max(fr):.2f}",
               f"New best scores under the competition rules: {sum(r['new_best_under_rules'] for r in port)} of 30 "
               f"hidden instances (portfolio of {len(solvers)} solvers x {a.runs} runs, see portfolio_best.csv)", ""]

    # 5. Development cost per session.
    dev = []
    for sj in sorted((ROOT / "sessions").glob("i*/session.json")):
        d = json.load(open(sj))
        sel = sj.parent / "final/selection.json"
        status = json.load(open(sel)).get("status") if sel.exists() else "not selected"
        dev.append({"focus": d["focus"], "wall_clock_s": d["wall_clock_s"], "commits": d["solver_commits"],
                    "final": status, **{f"tokens_{k}": v for k, v in d["tokens"].items()},
                    "cost_usd_reported": d["cost_usd_reported"], "cost_usd_estimated": d["cost_usd_estimated"]})
    write_csv(out / "development_cost.csv", dev)
    if dev:
        tot = sum(r["cost_usd_estimated"] for r in dev)
        md += [f"Development sessions: {len(dev)}, estimated spend ${tot:.2f} total, ${tot / len(dev):.2f} per session", ""]

    # 6. Hardware calibration.
    cal = ROOT / "results/calibration/scores.csv"
    if cal.exists():
        here = load_scores(cal).get("sdu-imada", {})
        crow = []
        for inst in HIDDEN:
            ours = [c for c in here.get(inst, []) if c is not None]
            pub = [c for t, c, _ in fin[inst] if t == "SDU" and c is not None]
            if ours and pub:
                crow.append({"instance": inst, "sdu_here_mean": round(st.mean(ours), 1),
                             "sdu_published_mean": round(st.mean(pub), 1),
                             "diff_pct": round(100 * (st.mean(ours) - st.mean(pub)) / st.mean(pub), 2)})
        write_csv(out / "calibration_sdu.csv", crow)
        if crow:
            md += [f"Calibration: SDU-IMADA on this hardware vs. published, mean cost difference "
                   f"{st.mean(r['diff_pct'] for r in crow):+.2f}% over {len(crow)} instances (positive = worse here)", ""]

    (out / "summary.md").write_text("\n".join(md) + "\n")
    print("\n".join(md))


if __name__ == "__main__":
    main()
