#!/usr/bin/env python3
"""Upper-bound note: new best-known solutions on the public instances, from the E3 runs.

For every public instance, takes the lowest-cost feasible run over all committed versions (E3, seeds
1-10, 600 s, 4 threads) and compares it with the living upper-bound table of the organisers. Every
selected solution is validated again with a fresh build of the official validator and with
harness/independent_check.py; an instance counts as improved only if both agree, there are no
violations and the cost is strictly below the table.

Inputs: results/e3/scores.csv and solutions/, results/summary/e3_versions.csv and e3_sessions.csv,
sessions/iNN/session.json, baselines/upper_bounds_20261029.csv (site commit 04f7bff of 23 Oct 2026,
checked against the live page on 29 Oct 2026), baselines/upper_bounds.csv (as retrieved on 21 Oct
2026), baselines/best_under_rules.csv, baselines/lower_bounds.csv (Guericke et al., arXiv:2511.04685v2,
Table 5).

Writes:
  results/note/ub_table.csv        per instance: bounds, the selected run, the final solver's runs, checks
  results/note/selected/iNN.json   the selected solutions, with .validator.txt and .check.txt
  paper/ub_note/generated/         table_ub.tex, table_components.tex, table_sessions.tex, numbers.tex,
                                   fig_gaps_below.csv, fig_gaps_above.csv, fig_medians.csv, fig_ticks.tex,
                                   prompt_i01.md (the prompt of session i01, for the appendix)

usage: note_ub.py
"""
import csv
import json
import pathlib
import shutil
import statistics as st
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "harness"))
import independent_check  # noqa: E402

OUT = ROOT / "results" / "note"
GEN = ROOT / "paper" / "ub_note" / "generated"
TEMPLATE = ROOT / "workspace_template"
VALIDATOR = ROOT / "work" / "note" / "validator"
PUBLISHED = ROOT / "work" / "note" / "published"
SITE = pathlib.Path("/home/uran/Documents/ihtp-llm/ihtc2024.github.io")   # clone of github.com/ihtc2024/ihtc2024.github.io
SITE_COMMIT = "04f7bff"   # 23 Oct 2026 "updated .gitignore", right after "updated batch of UB"


def table(path, key="instance"):
    return {r[key]: r for r in csv.DictReader(open(path))}


def pct(a, b):
    return round(100 * (a - b) / b, 2)


def validator():
    if not VALIDATOR.exists():
        VALIDATOR.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["g++", "-O3", "-std=c++20", f"-I{TEMPLATE}/include",
                        str(TEMPLATE / "validator" / "IHTP_Validator.cc"), "-o", str(VALIDATOR)], check=True)
    return VALIDATOR


def published(inst):
    """The solution file linked from the upper-bound table at SITE_COMMIT."""
    path = PUBLISHED / f"sol_{inst}.json"
    if not path.exists():
        PUBLISHED.mkdir(parents=True, exist_ok=True)
        path.write_bytes(subprocess.run(["git", "-C", str(SITE), "show",
                                         f"{SITE_COMMIT}:assets/files/solutions/public/IHTP/sol_{inst}.json"],
                                        capture_output=True, check=True).stdout)
    return path


def check(inst, sol, dest):
    """Fresh validator run and independent check; returns (violations, cost, agree)."""
    shutil.copyfile(sol, dest)
    vtxt = subprocess.run([str(validator()), str(inst), str(dest)], capture_output=True, text=True).stdout
    dest.with_suffix(".validator.txt").write_text(vtxt)
    viol, cost, comp = independent_check.parse_validator(vtxt)
    hard, soft, total, errors = independent_check.evaluate(json.load(open(inst)), json.load(open(dest)))
    nviol = sum(hard.values()) + len(errors)
    agree = nviol == viol and total == cost and all(soft[n] == comp[n] for n, _ in independent_check.COSTS)
    dest.with_suffix(".check.txt").write_text(
        f"violations {nviol}\n" + "".join(f"error: {e}\n" for e in errors)
        + "".join(f"{n} {soft[n]}\n" for n, _ in independent_check.COSTS) + f"total {total}\n"
        + ("AGREE with the validator\n" if agree else "DIFFER from the validator\n"))
    return viol, cost, agree


def main():
    ub = {k: int(v["cost"]) for k, v in table(ROOT / "baselines/upper_bounds_20261029.csv").items()}
    ub_old = {k: int(v["cost"]) for k, v in table(ROOT / "baselines/upper_bounds.csv").items()}
    rules = {k: int(v["cost"]) for k, v in table(ROOT / "baselines/best_under_rules.csv").items()}
    lb = {k: int(v["lower_bound"]) for k, v in table(ROOT / "baselines/lower_bounds.csv").items()}
    sessions = table(ROOT / "results/summary/e3_sessions.csv")
    minute = {(r["instance"], r["version"]): float(r["minute"])
              for r in csv.DictReader(open(ROOT / "results/summary/e3_versions.csv"))}
    runs = list(csv.DictReader(open(ROOT / "results/e3/scores.csv")))
    (OUT / "selected").mkdir(parents=True, exist_ok=True)
    GEN.mkdir(parents=True, exist_ok=True)

    rows = []
    for inst in sorted(sessions):
        s = sessions[inst]
        final = f"{inst}-{s['final_version']}"
        feas = [r for r in runs if r["instance"] == inst and r["feasible"] == "True"]
        # lowest cost; ties go to the final version, then to the lower seed
        best = min(feas, key=lambda r: (int(r["cost"]), r["solver"] != final, int(r["seed"])))
        fcost = sorted(int(r["cost"]) for r in feas if r["solver"] == final)
        version = best["solver"].split("-")[1]
        viol, cost, agree = check(TEMPLATE / "instances" / f"{inst}.json", ROOT / "results/e3" / best["solution"],
                                  OUT / "selected" / f"{inst}.json")
        assert cost == int(best["cost"]), (inst, cost, best["cost"])
        improved = viol == 0 and agree and cost < ub[inst]
        rows.append({
            "instance": inst, "upper_bound": ub[inst], "upper_bound_21oct": ub_old[inst],
            "best_under_rules": rules[inst], "lower_bound": lb[inst],
            "new_cost": cost, "improved": improved,
            "improvement": ub[inst] - cost if improved else "", "improvement_pct": -pct(cost, ub[inst]) if improved else "",
            "gap_to_ub_pct": pct(cost, ub[inst]), "gap_to_lb_pct": pct(cost, lb[inst]),
            "version": version, "versions": s["versions"], "is_final": best["solver"] == final,
            "commit_minute": minute[inst, version], "seed": best["seed"], "wall_s": best["wall_s"],
            "peak_solver_tasks": best["peak_solver_tasks"], "violations": viol, "independent_check": agree,
            "final_version": s["final_version"], "final_feasible_runs": len(fcost), "final_min": fcost[0],
            "final_median": st.median(fcost), "final_min_below_ub": fcost[0] < ub[inst],
            "final_median_below_ub": st.median(fcost) < ub[inst],
            "final_gaps_pct": " ".join(str(pct(c, ub[inst])) for c in fcost),
            "solution_sha256": subprocess.run(["sha256sum", str(OUT / "selected" / f"{inst}.json")],
                                              capture_output=True, text=True).stdout.split()[0],
        })
    with open(OUT / "ub_table.csv", "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]))
        w.writeheader()
        w.writerows(rows)

    imp = [r for r in rows if r["improved"]]
    write_table_ub(imp)
    write_table_components(imp)
    write_table_sessions()
    write_fig(rows)
    shutil.copyfile(ROOT / "sessions" / "i01" / "prompt.md", GEN / "prompt_i01.md")   # appendix, as sent
    n = {
        "nImproved": len(imp),
        "nImprovedFinal": sum(r["final_min_below_ub"] for r in rows),
        "nImprovedNonFinal": sum(not r["final_min_below_ub"] for r in imp),
        "nFinalMedianBelow": sum(r["final_median_below_ub"] for r in rows),
        "nImprovedVsOldTable": sum(r["new_cost"] < r["upper_bound_21oct"] for r in rows),
        "nBelowRules": sum(r["new_cost"] < r["best_under_rules"] for r in rows),
        "nFinalBelowRules": sum(r["final_min"] < r["best_under_rules"] for r in rows),
        "nAgree": sum(r["independent_check"] for r in rows),
        "minImprPct": f"{min(r['improvement_pct'] for r in imp):.2f}",
        "maxImprPct": f"{max(r['improvement_pct'] for r in imp):.2f}",
        "minImpr": min(r["improvement"] for r in imp), "maxImpr": max(r["improvement"] for r in imp),
        "nRuns": len(runs), "nFeasibleRuns": sum(r["feasible"] == "True" for r in runs),
        "maxWall": f"{max(float(r['wall_s']) for r in runs):.1f}",
        "maxTasks": max(int(r["peak_solver_tasks"] or 0) for r in runs),
        "nNotImproved": len(rows) - len(imp),
        "nTableMoved": sum(r["upper_bound"] != r["upper_bound_21oct"] for r in rows),
        **audit(),
    }
    (GEN / "numbers.tex").write_text("".join(f"\\newcommand{{\\{k}}}{{{v}}}\n" for k, v in n.items()))
    print(f"improved {n['nImproved']} of {len(rows)} (final solvers alone: {n['nImprovedFinal']}); "
          f"independent check agrees on {n['nAgree']} of {len(rows)}")
    for r in imp:
        print(f"  {r['instance']} {r['upper_bound']} -> {r['new_cost']} (-{r['improvement_pct']} %) "
              f"{r['version']}{' final' if r['is_final'] else ''} seed {r['seed']}")


def audit():
    """Egress and command audit over the 30 development sessions (session.json, egress.log)."""
    n = {"nConnections": 0, "nDenied": 0, "nWebSearch": 0, "nSuspicious": 0, "nRefusals": 0,
         "nBash": 0, "nToolCalls": 0, "nStoppedByLimit": 0}
    for d in sorted((ROOT / "sessions").glob("i[0-3][0-9]")):
        s = json.load(open(d / "session.json"))
        for line in open(d / "egress.log"):
            e = json.loads(line)
            if e["event"] == "allowed":
                n["nConnections"] += 1
                assert e["target"] == "api.anthropic.com:443", e
            elif e["event"] != "start":
                n["nDenied"] += 1
        n["nWebSearch"] += sum(m.get("webSearchRequests", 0) for m in s["model_usage_reported"].values())
        n["nSuspicious"] += len(s["suspicious_commands"])
        n["nRefusals"] += len(s["refusal_fallbacks"])
        n["nBash"] += s["tool_calls"].get("Bash", 0)
        n["nToolCalls"] += sum(s["tool_calls"].values())
        n["nStoppedByLimit"] += s["stopped_by_time_limit"]
    return n


def write_table_ub(imp):
    lines = []
    for r in imp:
        new = f"\\textbf{{{r['new_cost']}}}"
        ver = f"{r['version']}/{int(r['versions']):02d}" + ("" if r["is_final"] else "$^\\dagger$")
        fin = f"{r['final_min']}" if r["final_min_below_ub"] else f"({r['final_min']})"
        lines.append(f"{r['instance']} & {r['upper_bound']} & {new} & {r['improvement']} & "
                     f"{r['improvement_pct']:.2f} & {r['lower_bound']} & {r['gap_to_lb_pct']:.2f} & {ver} & "
                     f"{r['commit_minute']:.1f} & {fin} & {r['final_median']:.0f} \\\\")
    (GEN / "table_ub.tex").write_text("\n".join(lines) + "\n")


def write_table_components(imp):
    """Weighted cost components of the new solution minus those of the solution linked from the table,
    and the number of patients whose admission day differs (left out = not admitted)."""
    lines = []
    for r in imp:
        inst = r["instance"]
        data = json.load(open(TEMPLATE / "instances" / f"{inst}.json"))
        ours = json.load(open(OUT / "selected" / f"{inst}.json"))
        theirs = json.load(open(published(inst)))
        _, a, _, _ = independent_check.evaluate(data, ours)
        _, b, total_b, _ = independent_check.evaluate(data, theirs)
        assert total_b == r["upper_bound"], (inst, total_b, r["upper_bound"])
        w = data["weights"]
        diff = [w[k] * (a[n] - b[n]) for n, k in independent_check.COSTS]
        day = lambda sol: {p["id"]: p["admission_day"] for p in sol["patients"]}
        da, db = day(ours), day(theirs)
        moved = sum(da.get(p["id"], "none") != db.get(p["id"], "none") for p in data["patients"])
        lines.append(f"{inst} & " + " & ".join(f"{x:+d}" if x else "0" for x in diff)
                     + f" & {sum(diff):+d} & {moved}/{len(data['patients'])} \\\\")
    (GEN / "table_components.tex").write_text("\n".join(lines).replace("+", "$+$").replace("-", "$-$") + "\n")


def write_table_sessions():
    rows = []
    for d in sorted((ROOT / "sessions").glob("i[0-3][0-9]")):
        s = json.load(open(d / "session.json"))
        v = [r for r in csv.DictReader(open(ROOT / "results/summary/e3_versions.csv")) if r["instance"] == d.name]
        rows.append({"length": s["wall_clock_s"] / 60, "commits": len(v),
                     "first": float(v[0]["minute"]), "last": float(v[-1]["minute"]),
                     "tools": sum(s["tool_calls"].values()), "output": s["tokens"]["output"] / 1000,
                     "cost": s["cost_usd_reported"]})
    spec = [("Session length (min)", "length", "{:.1f}", True), ("Commits (versions)", "commits", "{:.0f}", True),
            ("Minute of the first commit", "first", "{:.1f}", False),
            ("Minute of the last commit", "last", "{:.1f}", False),
            ("Tool calls", "tools", "{:.0f}", True), ("Output tokens (thousands)", "output", "{:.1f}", True),
            ("API cost (USD)", "cost", "{:.2f}", True)]
    lines = []
    for label, k, fmt, total in spec:
        x = [r[k] for r in rows]
        cells = [fmt.format(min(x)), fmt.format(st.median(x)), fmt.format(max(x)),
                 fmt.format(sum(x)) if total else ""]
        lines.append(f"{label} & " + " & ".join(cells) + " \\\\")
    (GEN / "table_sessions.tex").write_text("\n".join(lines) + "\n")


def write_fig(rows):
    """The gap of every run of the final solvers to the upper bound, split into runs below and above it,
    and the median per instance; instances ordered by the median gap, x is the position."""
    order = sorted(rows, key=lambda r: r["final_median"] / r["upper_bound"])
    for name, keep in [("fig_gaps_below.csv", lambda g: g < 0), ("fig_gaps_above.csv", lambda g: g >= 0)]:
        with open(GEN / name, "w") as f:
            f.write("x gap\n")
            for x, r in enumerate(order, 1):
                f.writelines(f"{x} {g}\n" for g in map(float, r["final_gaps_pct"].split()) if keep(g))
    with open(GEN / "fig_medians.csv", "w") as f:
        f.write("x median\n")
        for x, r in enumerate(order, 1):
            f.write(f"{x} {pct(r['final_median'], r['upper_bound'])}\n")
    (GEN / "fig_ticks.tex").write_text(
        "\\pgfplotsset{instance ticks/.style={xtick={" + ",".join(str(x) for x in range(1, len(order) + 1))
        + "}, xticklabels={" + ",".join(r["instance"] for r in order) + "}}}\n")


if __name__ == "__main__":
    main()
