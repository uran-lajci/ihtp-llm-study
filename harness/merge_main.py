#!/usr/bin/env python3
"""Merge the six servers' results of the main experiment into one table and check them.

Run on the laptop after the packed results of the servers have been unpacked into
results/main/<SERVER>/. The records (one JSON file per run) are the source; the servers' own
scores.csv files are only progress logs.

usage: merge_main.py
  writes results/main/scores.csv   one row per run of the final solvers
         results/main/check.md     the checks below, with counts
  exits with status 1 if a check that must hold fails.

Must hold: every (final solver, instance, seed) has exactly one record; every instance was run
on its assigned server only; all servers used the same g++, the same slot layout and built
identical binaries; every run had the 600 s limit.
Reported: infeasible runs, runs over the time limit or killed, runs with more than 5 solver
tasks (main thread and 4 workers), disturbed runs (foreign CPU time above DISTURBED_CPU_SECONDS), the speed check.
"""
import collections
import csv
import json
import pathlib
import re
import statistics as st
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
MAIN = ROOT / "results" / "main"
FIELDS = ["solver", "session", "kind", "instance", "set", "server", "seed", "feasible", "violations", "cost",
          "wall_s", "over_time_limit", "killed_at_hard_limit", "exit_code", "peak_solver_tasks",
          "peak_tasks_source", "peak_memory_bytes", "cpus", "run_cpu_s", "foreign_cpu_s", "load1_start",
          "load1_end", "disturbed"]


def read(path):
    with open(path, newline="") as f:
        return list(csv.DictReader(f))


def config(name):
    text = (ROOT / "config" / "versions.txt").read_text()
    return re.search(rf'^{name}="?([^"#\n]*?)"?\s*(#.*)?$', text, re.M).group(1).strip()


def main():
    finals = read(ROOT / "config" / "solvers_final.csv")
    assign = read(ROOT / "config" / "assignment.csv")
    server_of = {r["instance"]: r["server"] for r in assign}
    set_of = {r["instance"]: r["set"] for r in assign}
    seeds = [int(s) for s in config("EVAL_SEEDS").split()]
    limit, disturbed_s = int(config("TIME_LIMIT")), float(config("DISTURBED_CPU_SECONDS"))
    servers = sorted(set(server_of.values()))
    errors, notes, rows = [], [], []

    for c in finals:
        for inst in sorted(server_of):
            for seed in seeds:
                rec = MAIN / server_of[inst] / "records" / c["solver"] / f"{inst}_s{seed}.json"
                if not rec.exists():
                    continue
                r = json.loads(rec.read_text())
                rows.append({**r, "solver": c["solver"], "session": c["session"], "kind": c["kind"],
                             "set": set_of[inst], "server": server_of[inst],
                             "disturbed": (r.get("foreign_cpu_s") or 0) > disturbed_s})
    want = len(finals) * len(server_of) * len(seeds)
    if len(rows) != want:
        missing = collections.Counter()
        have = {(r["solver"], r["instance"], r["seed"]) for r in rows}
        for c in finals:
            for inst in server_of:
                missing[server_of[inst]] += sum((c["solver"], inst, s) not in have for s in seeds)
        errors.append(f"{len(rows)} of {want} runs recorded; missing per server: "
                      + ", ".join(f"{s} {n}" for s, n in sorted(missing.items()) if n))

    # An instance must not have records on a server it is not assigned to.
    for server in servers:
        for rec in (MAIN / server / "records").glob("*/*_s*.json"):
            inst = rec.name.split("_s")[0]
            if not rec.name.endswith(".partial.json") and server_of.get(inst) != server:
                errors.append(f"{server} holds a record of {inst}, which belongs to {server_of.get(inst)}: {rec}")
                break
    for r in rows:
        if r["host"] != r["server"]:
            notes.append(f"host name {r['host']} differs from server name {r['server']} (IHTP_SERVER was set)")
            break
    if any(r["time_limit_s"] != limit for r in rows):
        errors.append(f"some runs did not have the {limit} s limit")

    builds = {s: {r["solver"]: r for r in read(MAIN / s / "builds.csv")} for s in servers if (MAIN / s / "builds.csv").exists()}
    if len(builds) != len(servers):
        errors.append("builds.csv missing for: " + " ".join(s for s in servers if s not in builds))
    gxx = {r["gxx"] for b in builds.values() for r in b.values()}
    if len(gxx) > 1:
        errors.append(f"different g++ versions on the servers: {sorted(gxx)}")
    differ = [c["solver"] for c in finals if len({b[c["solver"]]["binary_sha256"] for b in builds.values() if c["solver"] in b}) > 1]
    if differ:
        errors.append(f"binaries differ between servers for: {' '.join(differ)}")
    slots = {s: sorted({r["cpus"] for r in rows if r["server"] == s}) for s in servers}
    if len({tuple(v) for v in slots.values() if v}) > 1:
        errors.append(f"slot layouts differ between servers: {slots}")

    with open(MAIN / "scores.csv", "w", newline="") as f:
        w = csv.DictWriter(f, FIELDS, extrasaction="ignore", lineterminator="\n")
        w.writeheader()
        w.writerows(sorted(rows, key=lambda r: (r["kind"] != "specialist", r["solver"], r["instance"], r["seed"])))

    n = len(rows)
    count = lambda cond: sum(1 for r in rows if cond(r))
    out = ["# Main experiment: merge check", "",
           f"- Runs: {n} of {want} ({len(finals)} solvers x {len(server_of)} instances x {len(seeds)} seeds).",
           f"- g++: {', '.join(sorted(gxx)) or 'unknown'}; binaries identical on all servers: {'no' if differ else 'yes'}.",
           f"- Slots: {'; '.join(sorted({c for v in slots.values() for c in v}))}.",
           f"- Feasible: {count(lambda r: r['feasible'])}; infeasible: {count(lambda r: not r['feasible'])}.",
           f"- Over the time limit: {count(lambda r: r['over_time_limit'])}; killed at the hard limit: {count(lambda r: r['killed_at_hard_limit'])}.",
           f"- Solver tasks (the main thread plus its worker threads; 5 = main thread and 4 workers): "
           f"highest {max((r['peak_solver_tasks'] or 0 for r in rows), default=0)}, runs above 5: "
           f"{count(lambda r: (r['peak_solver_tasks'] or 0) > 5)} "
           f"(counted from: {', '.join(sorted({r['peak_tasks_source'] for r in rows})) or '-'}).",
           f"- Disturbed (other processes used more than {disturbed_s:g} s of CPU on the run's cores): {count(lambda r: r['disturbed'])}.", "",
           "| Server | Runs | Infeasible | Disturbed | Foreign CPU s, median | Foreign CPU s, max | Speed alone (s) | Speed together (s) |",
           "|---|---|---|---|---|---|---|---|"]
    for s in servers:
        mine = [r for r in rows if r["server"] == s]
        foreign = [r["foreign_cpu_s"] for r in mine if r.get("foreign_cpu_s") is not None]
        speed = read(MAIN / s / "speed_check.csv") if (MAIN / s / "speed_check.csv").exists() else []
        mean = lambda mode: (lambda v: f"{st.mean(v):.2f}" if v else "-")([float(r["seconds"]) for r in speed if r["mode"] == mode])
        out.append(f"| {s} | {len(mine)} | {sum(not r['feasible'] for r in mine)} | {sum(r['disturbed'] for r in mine)} | "
                   f"{st.median(foreign) if foreign else '-'} | {max(foreign) if foreign else '-'} | {mean('alone')} | {mean('together')} |")
    out += ["", "## Problems" if errors else "## No problems found", *[f"- {e}" for e in errors],
            *(["", "## Notes", *[f"- {x}" for x in notes]] if notes else [])]
    (MAIN / "check.md").write_text("\n".join(out) + "\n")
    print("\n".join(out))
    sys.exit(1 if errors else 0)


if __name__ == "__main__":
    main()
