#!/usr/bin/env python3
"""E3 and A3: every committed version on its focus instance (results/e3/scores.csv).

Writes to results/summary/:
  e3_versions.csv        per version: minute of the commit, feasible runs, cost statistics over the
                         feasible runs, gap of the median to the best result under the rules
  e3_sessions.csv        per session: first, best and final version, when the best was committed,
                         whether the final version is the best, improvement from v01 to final
  a3_transitions.csv     per committed change (consecutive versions): measured effect, joined with
                         the A1 change labels and the agent's own assessment
  a3_labels.csv          change label x measured effect (improved / no effect / worse)
  a3_agent_vs_measured.csv  the agent's assessment x measured effect
  e3_summary.md          the main numbers

Comparisons follow EXPERIMENTS.md (A3): two-sided Mann-Whitney U test on the 10 vs 10 runs, with an
infeasible run ranked below every feasible one (as in the competition ranking), so feasibility counts
first. Normal approximation with tie and continuity correction (what scipy uses for samples of this
size). A change is "improved" or "worse" at p < 0.05, otherwise "no_effect".

usage: analyze_e3.py
"""
import collections
import csv
import datetime
import json
import math
import pathlib
import statistics as st

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "results" / "summary"
ALPHA = 0.05
INF = float("inf")


def mann_whitney(x, y):
    """Two-sided p-value and U statistic of x; None costs (infeasible) rank below all feasible."""
    vals = [(INF if c is None else c, 0) for c in x] + [(INF if c is None else c, 1) for c in y]
    vals.sort(key=lambda v: v[0])
    n1, n2, n = len(x), len(y), len(vals)
    ranks, i, ties = [0.0] * n, 0, 0.0
    while i < n:
        j = i
        while j + 1 < n and vals[j + 1][0] == vals[i][0]:
            j += 1
        for k in range(i, j + 1):
            ranks[k] = (i + j) / 2 + 1
        t = j - i + 1
        ties += t ** 3 - t
        i = j + 1
    r1 = sum(r for r, (_, g) in zip(ranks, vals) if g == 0)
    u1 = r1 - n1 * (n1 + 1) / 2
    mu = n1 * n2 / 2
    var = n1 * n2 / 12 * ((n + 1) - ties / (n * (n - 1)))
    if var <= 0:
        return 1.0, u1
    z = max(abs(u1 - mu) - 0.5, 0) / math.sqrt(var)
    return math.erfc(z / math.sqrt(2)), u1


def effect(old, new):
    """Measured effect of going from runs `old` to runs `new` (lower cost is better)."""
    p, u_new = mann_whitney(new, old)
    if p >= ALPHA:
        return "no_effect", p
    return ("improved" if u_new < len(old) * len(new) / 2 else "worse"), p


def stats(costs):
    f = [c for c in costs if c is not None]
    return {"runs": len(costs), "feasible": len(f),
            "median": st.median(f) if f else None, "mean": round(st.mean(f), 1) if f else None,
            "sd": round(st.stdev(f), 1) if len(f) > 1 else None, "min": min(f) if f else None, "max": max(f) if f else None}


def sort_key(costs):
    """Order versions as the competition ranking would: feasibility first, then median, then mean."""
    s = stats(costs)
    return (-s["feasible"], s["median"] if s["median"] is not None else INF, s["mean"] if s["mean"] is not None else INF)


def write(name, rows, fields):
    with open(OUT / name, "w", newline="") as f:
        w = csv.DictWriter(f, fields)
        w.writeheader()
        w.writerows(rows)


def pct(a, b):
    return None if a is None or b in (None, 0) else round(100 * (a - b) / b, 2)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    runs = collections.defaultdict(list)
    for r in csv.DictReader(open(ROOT / "results/e3/scores.csv")):
        runs[r["solver"]].append(int(r["cost"]) if r["feasible"] == "True" else None)
    best_known = {r["instance"]: int(r["cost"]) for r in csv.DictReader(open(ROOT / "baselines/best_under_rules.csv"))}
    upper = {r["instance"]: int(r["cost"]) for r in csv.DictReader(open(ROOT / "baselines/upper_bounds.csv"))}
    versions = collections.defaultdict(list)
    for r in csv.DictReader(open(ROOT / "solver_versions/versions.csv")):
        start = json.load(open(ROOT / "sessions" / r["instance"] / "session.json"))["start_unix"]
        t = datetime.datetime.strptime(r["commit_time"], "%Y-%m-%d %H:%M:%S").timestamp()   # local time, as recorded
        versions[r["instance"]].append({**r, "minute": round((t - start) / 60, 1)})

    vrows, srows, trows = [], [], []
    for inst in sorted(versions):
        vs = sorted(versions[inst], key=lambda r: r["version"])
        c = {v["version"]: runs[f"{inst}-{v['version']}"] for v in vs}
        bk = best_known[inst]
        for v in vs:
            s = stats(c[v["version"]])
            vrows.append({"instance": inst, "version": v["version"], "minute": v["minute"], "message": v["message"],
                          "is_final": v["is_final"], **s, "gap_median_pct": pct(s["median"], bk), "gap_min_pct": pct(s["min"], bk)})
        names = [v["version"] for v in vs]
        best = min(names, key=lambda n: sort_key(c[n]))
        final = names[-1]
        p_fb = 1.0 if best == final else mann_whitney(c[final], c[best])[0]
        # The earliest version that is not significantly worse than the best one.
        early = next(n for n in names if n == best or mann_whitney(c[n], c[best])[0] >= ALPHA)
        minute = {v["version"]: v["minute"] for v in vs}
        eff = collections.Counter()
        for a, b in zip(names, names[1:]):
            e, p = effect(c[a], c[b])
            eff[e] += 1
            sa, sb = stats(c[a]), stats(c[b])
            trows.append({"instance": inst, "from_version": a, "to_version": b, "minute": minute[b],
                          "median_from": sa["median"], "median_to": sb["median"], "feasible_from": sa["feasible"], "feasible_to": sb["feasible"],
                          "delta_median_pct": pct(sb["median"], sa["median"]), "p": round(p, 4), "measured": e})
        s1, sf, sb_ = stats(c[names[0]]), stats(c[final]), stats(c[best])
        srows.append({"instance": inst, "versions": len(names), "best_known": bk, "upper_bound": upper[inst],
                      "v01_median": s1["median"], "v01_feasible": s1["feasible"], "final_version": final, "final_median": sf["median"],
                      "best_version": best, "best_minute": minute[best], "best_median": sb_["median"],
                      "final_is_best": best == final, "final_vs_best_p": round(p_fb, 4),
                      "final_significantly_worse_than_best": best != final and p_fb < ALPHA,
                      "earliest_not_worse_than_best": early, "earliest_minute": minute[early],
                      "improvement_v01_to_final_pct": pct(s1["median"], sf["median"]) if s1["median"] else None,
                      "gap_final_median_pct": pct(sf["median"], bk), "gap_best_median_pct": pct(sb_["median"], bk),
                      "final_min": sf["min"], "final_min_below_best_known": sf["min"] < bk, "final_min_below_upper_bound": sf["min"] < upper[inst],
                      "final_median_below_upper_bound": sf["median"] < upper[inst], "gap_final_min_to_upper_bound_pct": pct(sf["min"], upper[inst]),
                      "transitions_improved": eff["improved"], "transitions_no_effect": eff["no_effect"], "transitions_worse": eff["worse"]})

    # A3: join the measured effect of each commit with the A1 coding of that change.
    coded = {(r["instance"], r["from_version"], r["to_version"]): r
             for r in csv.DictReader(open(ROOT / "results/analysis/changes.csv")) if r["kind"] == "commit"}
    for t in trows:
        k = coded.get((t["instance"], t["from_version"], t["to_version"]), {})
        t["labels"] = k.get("labels", "")
        t["agent_assessment"] = k.get("agent_assessment", "")
        t["description"] = k.get("description", "")
    by_label = collections.defaultdict(collections.Counter)
    for t in trows:
        for lab in filter(None, (x.strip() for x in t["labels"].split(";"))):
            by_label[lab][t["measured"]] += 1
            by_label[lab]["n"] += 1
    lrows = [{"label": lab, "n": c["n"], "improved": c["improved"], "no_effect": c["no_effect"], "worse": c["worse"],
              "improved_pct": round(100 * c["improved"] / c["n"], 1)} for lab, c in sorted(by_label.items(), key=lambda x: -x[1]["n"])]
    conf = collections.defaultdict(collections.Counter)
    for t in trows:
        conf[t["agent_assessment"]][t["measured"]] += 1
    crows = [{"agent_assessment": a, "n": sum(c.values()), "measured_improved": c["improved"],
              "measured_no_effect": c["no_effect"], "measured_worse": c["worse"]} for a, c in sorted(conf.items())]

    vf = ["instance", "version", "minute", "message", "is_final", "runs", "feasible", "median", "mean", "sd", "min", "max", "gap_median_pct", "gap_min_pct"]
    write("e3_versions.csv", vrows, vf)
    write("e3_sessions.csv", srows, list(srows[0]))
    write("a3_transitions.csv", trows, list(trows[0]))
    write("a3_labels.csv", lrows, ["label", "n", "improved", "no_effect", "worse", "improved_pct"])
    write("a3_agent_vs_measured.csv", crows, list(crows[0]))

    n = len(srows)
    meas = collections.Counter(t["measured"] for t in trows)
    md = ["# E3 and A3: summary", "",
          f"{len(vrows)} versions × 10 seeds on their focus instance; {sum(r['feasible'] for r in vrows)} of {10 * len(vrows)} runs feasible.", "",
          "## Where the best version is", "",
          f"- Final version is the best (lowest median, feasibility first): {sum(r['final_is_best'] for r in srows)} of {n} sessions.",
          f"- Final version significantly worse than the session's best (p < {ALPHA}): {sum(r['final_significantly_worse_than_best'] for r in srows)} of {n}.",
          f"- Minute of the best version's commit: median {st.median(r['best_minute'] for r in srows):.1f}, range {min(r['best_minute'] for r in srows)}–{max(r['best_minute'] for r in srows)}.",
          f"- Earliest version not significantly worse than the best: median minute {st.median(r['earliest_minute'] for r in srows):.1f}.",
          f"- Improvement of the median from v01 to the final version: median {st.median(r['improvement_v01_to_final_pct'] for r in srows if r['improvement_v01_to_final_pct'] is not None):.2f} %.",
          f"- Gap of the final median to the best result under the rules: median {st.median(r['gap_final_median_pct'] for r in srows):.2f} %, range {min(r['gap_final_median_pct'] for r in srows)} to {max(r['gap_final_median_pct'] for r in srows)} %.",
          "", "## Final solvers against the published results", "",
          "Published results: `baselines/best_under_rules.csv` (best results under the competition rules) and `baselines/upper_bounds.csv` (best known, any method and time), retrieved 21 Oct 2026. E3 ran on a different machine than the competition.", "",
          f"- Median of 10 runs below the best result under the rules: {sum(r['final_median'] < r['best_known'] for r in srows)} of {n} instances.",
          f"- Median of 10 runs below the upper bound: {sum(r['final_median_below_upper_bound'] for r in srows)} of {n}.",
          f"- Best of 10 runs below the best result under the rules: {sum(r['final_min_below_best_known'] for r in srows)} of {n}.",
          f"- Best of 10 runs below the upper bound (new best known solution): {sum(r['final_min_below_upper_bound'] for r in srows)} of {n}: "
          + ", ".join(f"{r['instance']} {r['final_min']} vs {r['upper_bound']} ({r['gap_final_min_to_upper_bound_pct']} %)" for r in srows if r['final_min_below_upper_bound']) + ".",
          "", "## Committed changes (A3)", "",
          f"{len(trows)} changes between consecutive versions: {meas['improved']} improved, {meas['no_effect']} no measurable effect, {meas['worse']} worse (p < {ALPHA}, 10 vs 10 runs, no correction for multiple tests).", "",
          "| Agent's own assessment | n | measured improved | no effect | worse |", "|---|---|---|---|---|"]
    md += [f"| {r['agent_assessment']} | {r['n']} | {r['measured_improved']} | {r['measured_no_effect']} | {r['measured_worse']} |" for r in crows]
    md += ["", "| Change label | n | improved | no effect | worse |", "|---|---|---|---|---|"]
    md += [f"| {r['label']} | {r['n']} | {r['improved']} | {r['no_effect']} | {r['worse']} |" for r in lrows]
    (OUT / "e3_summary.md").write_text("\n".join(md) + "\n")
    print("\n".join(md))


if __name__ == "__main__":
    main()
